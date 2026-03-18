// Copyright NALWorlds Team. All Rights Reserved.

#include "Quest/UWQuestGeneratorSubsystem.h"
#include "Quest/UWQuestTemplate.h"
#include "Quest/UWQuestTags.h"
#include "UWProgression.h"

// ============================================================================
// Lifecycle
// ============================================================================

void UUWQuestGeneratorSubsystem::Initialize(FSubsystemCollectionBase& InCollection)
{
	Super::Initialize(InCollection);

	UE_LOG(LogUWProgression, Log, TEXT("UWQuestGeneratorSubsystem: Initialized"));
}

void UUWQuestGeneratorSubsystem::Deinitialize()
{
	RegisteredTemplates.Empty();
	AvailableQuests.Empty();
	ActiveQuests.Empty();
	CompletedQuestIds.Empty();

	UE_LOG(LogUWProgression, Log, TEXT("UWQuestGeneratorSubsystem: Deinitialized"));

	Super::Deinitialize();
}

// ============================================================================
// Template Registration
// ============================================================================

void UUWQuestGeneratorSubsystem::RegisterTemplate(UUWQuestTemplate* InTemplate)
{
	if (!InTemplate)
	{
		UE_LOG(LogUWProgression, Warning, TEXT("UWQuestGeneratorSubsystem::RegisterTemplate: null template"));
		return;
	}

	if (RegisteredTemplates.Contains(InTemplate))
	{
		UE_LOG(LogUWProgression, Verbose, TEXT("UWQuestGeneratorSubsystem::RegisterTemplate: Template '%s' already registered"),
			*InTemplate->GetName());
		return;
	}

	RegisteredTemplates.Add(InTemplate);

	UE_LOG(LogUWProgression, Log, TEXT("UWQuestGeneratorSubsystem::RegisterTemplate: Registered '%s' (total: %d)"),
		*InTemplate->GetName(), RegisteredTemplates.Num());
}

void UUWQuestGeneratorSubsystem::UnregisterTemplate(UUWQuestTemplate* InTemplate)
{
	if (!InTemplate)
	{
		return;
	}

	const int32 Removed = RegisteredTemplates.Remove(InTemplate);
	if (Removed > 0)
	{
		UE_LOG(LogUWProgression, Log, TEXT("UWQuestGeneratorSubsystem::UnregisterTemplate: Unregistered '%s' (total: %d)"),
			*InTemplate->GetName(), RegisteredTemplates.Num());
	}
}

const TArray<UUWQuestTemplate*>& UUWQuestGeneratorSubsystem::GetRegisteredTemplates() const
{
	// TArray<TObjectPtr<T>> is layout-compatible with TArray<T*>
	return reinterpret_cast<const TArray<UUWQuestTemplate*>&>(RegisteredTemplates);
}

// ============================================================================
// Quest Generation
// ============================================================================

FUWGeneratedQuest UUWQuestGeneratorSubsystem::GenerateQuest(
	const FGameplayTagContainer& InWorldContext,
	int32 InPlayerLevel)
{
	FUWGeneratedQuest Result;

	// Filter templates
	TArray<UUWQuestTemplate*> Candidates = FilterTemplates(InWorldContext, InPlayerLevel);
	if (Candidates.Num() == 0)
	{
		UE_LOG(LogUWProgression, Warning,
			TEXT("UWQuestGeneratorSubsystem::GenerateQuest: No matching templates for level %d, world tags: %s"),
			InPlayerLevel, *InWorldContext.ToString());
		return Result;
	}

	// Pick a random template
	const int32 TemplateIndex = FMath::RandRange(0, Candidates.Num() - 1);
	UUWQuestTemplate* ChosenTemplate = Candidates[TemplateIndex];

	// Generate unique quest ID
	FGuid NewId = FGuid::NewGuid();
	while (IsQuestIdInUse(NewId))
	{
		NewId = FGuid::NewGuid();
	}

	Result.QuestId = NewId;
	Result.QuestType = ChosenTemplate->QuestType;
	Result.DifficultyTag = ChosenTemplate->DifficultyTag;
	Result.CurrentState = UWTags::QuestState_Available;
	Result.TimeLimitSeconds = ChosenTemplate->TimeLimitSeconds;
	Result.TimeRemainingSeconds = ChosenTemplate->TimeLimitSeconds;

	// ---- Generate objectives ----
	for (const FUWObjectiveTemplate& ObjTemplate : ChosenTemplate->ObjectiveTemplates)
	{
		FUWGeneratedObjective Objective;
		Objective.Type = ObjTemplate.ObjectiveType;
		Objective.TargetTags = ObjTemplate.RequiredTargetTags;
		Objective.CurrentCount = 0;
		Objective.bCompleted = false;

		// Randomize count within min/max range
		int32 RawCount = FMath::RandRange(ObjTemplate.MinCount, ObjTemplate.MaxCount);

		// Scale count by difficulty
		const float DiffScale = GetDifficultyMultiplier(ChosenTemplate->DifficultyTag);
		Objective.RequiredCount = FMath::Max(1, FMath::RoundToInt32(RawCount * DiffScale));

		// Format objective description
		if (!ObjTemplate.DescriptionFormat.IsEmpty())
		{
			FFormatNamedArguments Args;
			Args.Add(TEXT("Count"), FText::AsNumber(Objective.RequiredCount));

			// Extract a target name from the first target tag if available
			if (ObjTemplate.RequiredTargetTags.Num() > 0)
			{
				const FGameplayTag FirstTag = ObjTemplate.RequiredTargetTags.First();
				const FString TagStr = FirstTag.GetTagName().ToString();
				// Use the leaf portion of the tag as target name
				int32 LastDot = INDEX_NONE;
				if (TagStr.FindLastChar(TEXT('.'), LastDot))
				{
					Args.Add(TEXT("TargetName"), FText::FromString(TagStr.Mid(LastDot + 1)));
				}
				else
				{
					Args.Add(TEXT("TargetName"), FText::FromString(TagStr));
				}
			}
			else
			{
				Args.Add(TEXT("TargetName"), FText::FromString(TEXT("targets")));
			}

			Objective.Description = FText::Format(ObjTemplate.DescriptionFormat, Args);
		}
		else
		{
			// Auto-generate a description from type and count
			Objective.Description = FText::Format(
				NSLOCTEXT("UWQuestGen", "AutoObjDesc", "{Type}: {Count}"),
				FFormatNamedArguments{
					{TEXT("Type"), FText::FromString(ObjTemplate.ObjectiveType.GetTagName().ToString())},
					{TEXT("Count"), FText::AsNumber(Objective.RequiredCount)}
				});
		}

		Result.Objectives.Add(MoveTemp(Objective));
	}

	// ---- Select rewards ----
	const float DiffMult = GetDifficultyMultiplier(ChosenTemplate->DifficultyTag);

	// Scale XP by difficulty
	Result.XPReward = ChosenTemplate->BaseXPReward * DiffMult;

	// Select 1-3 rewards from the pool based on difficulty
	if (ChosenTemplate->PossibleRewards.Num() > 0)
	{
		int32 NumRewardsToSelect = 1;
		if (ChosenTemplate->DifficultyTag == UWTags::QuestDifficulty_Hard ||
			ChosenTemplate->DifficultyTag == UWTags::QuestDifficulty_Elite)
		{
			NumRewardsToSelect = 2;
		}
		else if (ChosenTemplate->DifficultyTag == UWTags::QuestDifficulty_Legendary)
		{
			NumRewardsToSelect = 3;
		}

		NumRewardsToSelect = FMath::Min(NumRewardsToSelect, ChosenTemplate->PossibleRewards.Num());
		Result.Rewards = SelectWeightedRewards(ChosenTemplate->PossibleRewards, NumRewardsToSelect);

		// Scale reward values by difficulty
		for (FUWRewardEntry& Reward : Result.Rewards)
		{
			const float BaseValue = FMath::FRandRange(Reward.MinValue, Reward.MaxValue);
			const float ScaledValue = BaseValue * DiffMult;
			Reward.MinValue = ScaledValue;
			Reward.MaxValue = ScaledValue;
		}
	}

	// ---- Format name and description ----
	Result.QuestName = FormatQuestName(ChosenTemplate, Result.Objectives);
	Result.QuestDescription = FormatQuestDescription(Result);

	UE_LOG(LogUWProgression, Log,
		TEXT("UWQuestGeneratorSubsystem::GenerateQuest: Generated '%s' (ID=%s, Type=%s, Diff=%s, Objectives=%d, Rewards=%d)"),
		*Result.QuestName.ToString(),
		*Result.QuestId.ToString(),
		*Result.QuestType.ToString(),
		*Result.DifficultyTag.ToString(),
		Result.Objectives.Num(),
		Result.Rewards.Num());

	return Result;
}

void UUWQuestGeneratorSubsystem::RefreshAvailableQuests(
	const FGameplayTagContainer& InWorldContext,
	int32 InPlayerLevel)
{
	// Remove completed and failed quests from available pool
	AvailableQuests.RemoveAll([](const FUWGeneratedQuest& Quest)
	{
		return Quest.IsCompleted() || Quest.IsFailed();
	});

	// Generate new quests to fill up to MaxAvailableQuests
	int32 QuestsToGenerate = MaxAvailableQuests - AvailableQuests.Num();
	int32 FailedAttempts = 0;
	const int32 MaxFailedAttempts = QuestsToGenerate * 3; // Prevent infinite loops

	while (QuestsToGenerate > 0 && FailedAttempts < MaxFailedAttempts)
	{
		FUWGeneratedQuest NewQuest = GenerateQuest(InWorldContext, InPlayerLevel);
		if (NewQuest.IsValid())
		{
			AvailableQuests.Add(MoveTemp(NewQuest));
			OnQuestGenerated.Broadcast(AvailableQuests.Last());
			QuestsToGenerate--;
			FailedAttempts = 0; // Reset on success
		}
		else
		{
			FailedAttempts++;
		}
	}

	if (FailedAttempts >= MaxFailedAttempts)
	{
		UE_LOG(LogUWProgression, Warning,
			TEXT("UWQuestGeneratorSubsystem::RefreshAvailableQuests: Could not fill pool. Available: %d / %d (no matching templates?)"),
			AvailableQuests.Num(), MaxAvailableQuests);
	}
	else
	{
		UE_LOG(LogUWProgression, Log,
			TEXT("UWQuestGeneratorSubsystem::RefreshAvailableQuests: Pool refreshed. Available: %d, Active: %d"),
			AvailableQuests.Num(), ActiveQuests.Num());
	}
}

// ============================================================================
// Quest Management
// ============================================================================

bool UUWQuestGeneratorSubsystem::AcceptQuest(const FGuid& InQuestId)
{
	FUWGeneratedQuest* Quest = FindAvailableQuest(InQuestId);
	if (!Quest)
	{
		UE_LOG(LogUWProgression, Warning,
			TEXT("UWQuestGeneratorSubsystem::AcceptQuest: Quest %s not found in available pool"),
			*InQuestId.ToString());
		return false;
	}

	if (!Quest->IsAvailable())
	{
		UE_LOG(LogUWProgression, Warning,
			TEXT("UWQuestGeneratorSubsystem::AcceptQuest: Quest %s is not in Available state (state=%s)"),
			*InQuestId.ToString(), *Quest->CurrentState.ToString());
		return false;
	}

	// Move to active pool
	Quest->CurrentState = UWTags::QuestState_Active;

	// Copy to active list before removing from available
	FUWGeneratedQuest QuestCopy = *Quest;
	ActiveQuests.Add(MoveTemp(QuestCopy));

	// Remove from available
	AvailableQuests.RemoveAll([&InQuestId](const FUWGeneratedQuest& Q)
	{
		return Q.QuestId == InQuestId;
	});

	UE_LOG(LogUWProgression, Log,
		TEXT("UWQuestGeneratorSubsystem::AcceptQuest: Accepted '%s' (ID=%s). Active: %d"),
		*ActiveQuests.Last().QuestName.ToString(),
		*InQuestId.ToString(),
		ActiveQuests.Num());

	OnQuestAccepted.Broadcast(InQuestId);
	return true;
}

bool UUWQuestGeneratorSubsystem::AbandonQuest(const FGuid& InQuestId)
{
	FUWGeneratedQuest* Quest = FindActiveQuest(InQuestId);
	if (!Quest)
	{
		UE_LOG(LogUWProgression, Warning,
			TEXT("UWQuestGeneratorSubsystem::AbandonQuest: Quest %s not found in active pool"),
			*InQuestId.ToString());
		return false;
	}

	UE_LOG(LogUWProgression, Log,
		TEXT("UWQuestGeneratorSubsystem::AbandonQuest: Abandoning '%s' (ID=%s)"),
		*Quest->QuestName.ToString(),
		*InQuestId.ToString());

	FailQuest(*Quest);
	return true;
}

// ============================================================================
// Objective Progress
// ============================================================================

void UUWQuestGeneratorSubsystem::UpdateObjectiveProgress(
	const FGuid& InQuestId,
	FGameplayTag InObjectiveType,
	const FGameplayTagContainer& InTargetTags,
	int32 InAmount)
{
	FUWGeneratedQuest* Quest = FindActiveQuest(InQuestId);
	if (!Quest)
	{
		UE_LOG(LogUWProgression, Warning,
			TEXT("UWQuestGeneratorSubsystem::UpdateObjectiveProgress: Quest %s not found in active pool"),
			*InQuestId.ToString());
		return;
	}

	if (!Quest->IsActive())
	{
		UE_LOG(LogUWProgression, Warning,
			TEXT("UWQuestGeneratorSubsystem::UpdateObjectiveProgress: Quest %s is not active (state=%s)"),
			*InQuestId.ToString(), *Quest->CurrentState.ToString());
		return;
	}

	bool bAnyUpdated = false;

	for (int32 ObjIdx = 0; ObjIdx < Quest->Objectives.Num(); ObjIdx++)
	{
		FUWGeneratedObjective& Obj = Quest->Objectives[ObjIdx];

		// Skip completed objectives
		if (Obj.IsComplete())
		{
			continue;
		}

		// Check objective type matches
		if (!Obj.Type.MatchesTagExact(InObjectiveType))
		{
			continue;
		}

		// Check target tags match (if objective has required target tags)
		if (Obj.TargetTags.Num() > 0 && !InTargetTags.HasAll(Obj.TargetTags))
		{
			continue;
		}

		// Update progress
		const int32 OldCount = Obj.CurrentCount;
		Obj.CurrentCount = FMath::Min(Obj.CurrentCount + InAmount, Obj.RequiredCount);

		// Check if newly completed
		if (Obj.CurrentCount >= Obj.RequiredCount)
		{
			Obj.bCompleted = true;
		}

		if (Obj.CurrentCount != OldCount)
		{
			bAnyUpdated = true;

			UE_LOG(LogUWProgression, Verbose,
				TEXT("UWQuestGeneratorSubsystem: Objective[%d] progress %d/%d (type=%s) in quest %s"),
				ObjIdx, Obj.CurrentCount, Obj.RequiredCount,
				*Obj.Type.ToString(), *InQuestId.ToString());

			OnObjectiveUpdated.Broadcast(InQuestId, ObjIdx);
		}
	}

	// Check if all objectives are complete
	if (bAnyUpdated && Quest->AreAllObjectivesComplete())
	{
		CompleteQuest(*Quest);
	}
}

// ============================================================================
// Time Management
// ============================================================================

void UUWQuestGeneratorSubsystem::TickActiveQuests(float InDeltaTime)
{
	// Iterate in reverse so removal during iteration is safe
	for (int32 Idx = ActiveQuests.Num() - 1; Idx >= 0; Idx--)
	{
		FUWGeneratedQuest& Quest = ActiveQuests[Idx];

		if (!Quest.IsActive())
		{
			continue;
		}

		// Only tick time for quests with a time limit
		if (Quest.TimeLimitSeconds <= 0.0f)
		{
			continue;
		}

		Quest.TimeRemainingSeconds -= InDeltaTime;

		if (Quest.TimeRemainingSeconds <= 0.0f)
		{
			Quest.TimeRemainingSeconds = 0.0f;

			UE_LOG(LogUWProgression, Log,
				TEXT("UWQuestGeneratorSubsystem::TickActiveQuests: Quest '%s' (ID=%s) expired"),
				*Quest.QuestName.ToString(), *Quest.QuestId.ToString());

			FailQuest(Quest);
		}
	}
}

// ============================================================================
// Queries
// ============================================================================

TArray<FUWGeneratedQuest> UUWQuestGeneratorSubsystem::GetAvailableQuests() const
{
	return AvailableQuests;
}

TArray<FUWGeneratedQuest> UUWQuestGeneratorSubsystem::GetActiveQuests() const
{
	return ActiveQuests;
}

bool UUWQuestGeneratorSubsystem::FindQuest(const FGuid& InQuestId, FUWGeneratedQuest& OutQuest) const
{
	const FUWGeneratedQuest* Found = FindQuestInternal(InQuestId);
	if (Found)
	{
		OutQuest = *Found;
		return true;
	}
	return false;
}

// ============================================================================
// Private: Template Filtering
// ============================================================================

TArray<UUWQuestTemplate*> UUWQuestGeneratorSubsystem::FilterTemplates(
	const FGameplayTagContainer& InWorldContext,
	int32 InPlayerLevel) const
{
	TArray<UUWQuestTemplate*> Result;

	for (const TObjectPtr<UUWQuestTemplate>& TemplatePtr : RegisteredTemplates)
	{
		UUWQuestTemplate* Template = TemplatePtr.Get();
		if (!Template)
		{
			continue;
		}

		// Check player level range
		if (Template->MinPlayerLevel > 0 && InPlayerLevel < Template->MinPlayerLevel)
		{
			continue;
		}
		if (Template->MaxPlayerLevel > 0 && InPlayerLevel > Template->MaxPlayerLevel)
		{
			continue;
		}

		// Check required world tags — all template tags must be present in world context
		if (Template->RequiredWorldTags.Num() > 0 && !InWorldContext.HasAll(Template->RequiredWorldTags))
		{
			continue;
		}

		// Check prerequisite quest tags — for now we skip prerequisite checking
		// if there are no completed quests to reference. In a full implementation,
		// this would cross-reference with the player's completed quest history.
		// Prerequisite tags are stored as FGameplayTagContainer: each tag represents
		// a quest type that must have been completed.
		// For simplicity, if prerequisites are specified but no quests have been
		// completed yet, skip this template.
		if (Template->PrerequisiteQuestTags.Num() > 0 && CompletedQuestIds.Num() == 0)
		{
			continue;
		}

		// Template must have at least one objective template
		if (Template->ObjectiveTemplates.Num() == 0)
		{
			UE_LOG(LogUWProgression, Verbose,
				TEXT("UWQuestGeneratorSubsystem::FilterTemplates: Skipping template '%s' — no objective templates"),
				*Template->GetName());
			continue;
		}

		Result.Add(Template);
	}

	return Result;
}

// ============================================================================
// Private: Weighted Reward Selection
// ============================================================================

TArray<FUWRewardEntry> UUWQuestGeneratorSubsystem::SelectWeightedRewards(
	const TArray<FUWRewardEntry>& InRewardPool,
	int32 InNumRewards) const
{
	TArray<FUWRewardEntry> Selected;

	if (InRewardPool.Num() == 0 || InNumRewards <= 0)
	{
		return Selected;
	}

	// Build a working copy of indices and weights for selection without replacement
	TArray<int32> RemainingIndices;
	TArray<float> RemainingWeights;
	RemainingIndices.Reserve(InRewardPool.Num());
	RemainingWeights.Reserve(InRewardPool.Num());

	for (int32 Idx = 0; Idx < InRewardPool.Num(); Idx++)
	{
		RemainingIndices.Add(Idx);
		RemainingWeights.Add(FMath::Max(InRewardPool[Idx].Weight, 0.01f));
	}

	const int32 ActualCount = FMath::Min(InNumRewards, InRewardPool.Num());

	for (int32 Pick = 0; Pick < ActualCount; Pick++)
	{
		// Calculate total weight of remaining items
		float TotalWeight = 0.0f;
		for (float W : RemainingWeights)
		{
			TotalWeight += W;
		}

		if (TotalWeight <= 0.0f)
		{
			break;
		}

		// Roll a random value in [0, TotalWeight)
		float Roll = FMath::FRandRange(0.0f, TotalWeight);

		// Walk through and find the selected item
		int32 SelectedIdx = RemainingIndices.Num() - 1; // Fallback to last
		float Accumulated = 0.0f;
		for (int32 RIdx = 0; RIdx < RemainingIndices.Num(); RIdx++)
		{
			Accumulated += RemainingWeights[RIdx];
			if (Roll < Accumulated)
			{
				SelectedIdx = RIdx;
				break;
			}
		}

		// Add the selected reward
		const int32 PoolIndex = RemainingIndices[SelectedIdx];
		FUWRewardEntry SelectedReward = InRewardPool[PoolIndex];

		// Randomize the value within MinValue..MaxValue
		const float Value = FMath::FRandRange(SelectedReward.MinValue, SelectedReward.MaxValue);
		SelectedReward.MinValue = Value;
		SelectedReward.MaxValue = Value;

		Selected.Add(MoveTemp(SelectedReward));

		// Remove from remaining pool (selection without replacement)
		RemainingIndices.RemoveAt(SelectedIdx);
		RemainingWeights.RemoveAt(SelectedIdx);
	}

	return Selected;
}

// ============================================================================
// Private: Difficulty Multiplier
// ============================================================================

float UUWQuestGeneratorSubsystem::GetDifficultyMultiplier(const FGameplayTag& InDifficultyTag) const
{
	if (InDifficultyTag == UWTags::QuestDifficulty_Trivial)
	{
		return 0.5f;
	}
	if (InDifficultyTag == UWTags::QuestDifficulty_Easy)
	{
		return 0.75f;
	}
	if (InDifficultyTag == UWTags::QuestDifficulty_Normal)
	{
		return 1.0f;
	}
	if (InDifficultyTag == UWTags::QuestDifficulty_Hard)
	{
		return 1.5f;
	}
	if (InDifficultyTag == UWTags::QuestDifficulty_Elite)
	{
		return 2.0f;
	}
	if (InDifficultyTag == UWTags::QuestDifficulty_Legendary)
	{
		return 3.0f;
	}

	// Default to Normal if tag not recognized
	return 1.0f;
}

// ============================================================================
// Private: Name/Description Formatting
// ============================================================================

FText UUWQuestGeneratorSubsystem::FormatQuestName(
	const UUWQuestTemplate* InTemplate,
	const TArray<FUWGeneratedObjective>& InObjectives) const
{
	if (!InTemplate)
	{
		return FText::GetEmpty();
	}

	if (InTemplate->TemplateNameFormat.IsEmpty())
	{
		// Auto-generate from quest type
		return FText::Format(
			NSLOCTEXT("UWQuestGen", "AutoQuestName", "{0} Quest"),
			FText::FromString(InTemplate->QuestType.GetTagName().ToString()));
	}

	// Substitute tokens in the template name format
	FFormatNamedArguments Args;

	// {Count} — total required count from first objective
	if (InObjectives.Num() > 0)
	{
		Args.Add(TEXT("Count"), FText::AsNumber(InObjectives[0].RequiredCount));
	}
	else
	{
		Args.Add(TEXT("Count"), FText::AsNumber(0));
	}

	// {TargetName} — extracted from first objective's target tags
	FText TargetName = FText::FromString(TEXT("targets"));
	if (InObjectives.Num() > 0 && InObjectives[0].TargetTags.Num() > 0)
	{
		const FGameplayTag FirstTag = InObjectives[0].TargetTags.First();
		const FString TagStr = FirstTag.GetTagName().ToString();
		int32 LastDot = INDEX_NONE;
		if (TagStr.FindLastChar(TEXT('.'), LastDot))
		{
			TargetName = FText::FromString(TagStr.Mid(LastDot + 1));
		}
		else
		{
			TargetName = FText::FromString(TagStr);
		}
	}
	Args.Add(TEXT("TargetName"), TargetName);

	// {Location} — placeholder for world-context driven location
	Args.Add(TEXT("Location"), FText::FromString(TEXT("the area")));

	return FText::Format(InTemplate->TemplateNameFormat, Args);
}

FText UUWQuestGeneratorSubsystem::FormatQuestDescription(const FUWGeneratedQuest& InQuest) const
{
	if (InQuest.Objectives.Num() == 0)
	{
		return FText::GetEmpty();
	}

	// Build description from objectives
	FString DescBuilder;

	for (int32 Idx = 0; Idx < InQuest.Objectives.Num(); Idx++)
	{
		const FUWGeneratedObjective& Obj = InQuest.Objectives[Idx];

		if (Idx > 0)
		{
			DescBuilder += TEXT("\n");
		}

		if (!Obj.Description.IsEmpty())
		{
			DescBuilder += FString::Printf(TEXT("- %s"), *Obj.Description.ToString());
		}
		else
		{
			DescBuilder += FString::Printf(TEXT("- %s: %d"),
				*Obj.Type.GetTagName().ToString(), Obj.RequiredCount);
		}
	}

	// Append reward summary
	if (InQuest.Rewards.Num() > 0 || InQuest.XPReward > 0.0f)
	{
		DescBuilder += TEXT("\n\nRewards:");

		if (InQuest.XPReward > 0.0f)
		{
			DescBuilder += FString::Printf(TEXT("\n- %d XP"), FMath::RoundToInt32(InQuest.XPReward));
		}

		for (const FUWRewardEntry& Reward : InQuest.Rewards)
		{
			// Extract leaf name from reward type tag
			const FString TagStr = Reward.RewardType.GetTagName().ToString();
			int32 LastDot = INDEX_NONE;
			FString RewardName;
			if (TagStr.FindLastChar(TEXT('.'), LastDot))
			{
				RewardName = TagStr.Mid(LastDot + 1);
			}
			else
			{
				RewardName = TagStr;
			}

			DescBuilder += FString::Printf(TEXT("\n- %d %s"),
				FMath::RoundToInt32(Reward.MinValue), *RewardName);
		}
	}

	// Append time limit info
	if (InQuest.TimeLimitSeconds > 0.0f)
	{
		const int32 Minutes = FMath::FloorToInt32(InQuest.TimeLimitSeconds / 60.0f);
		const int32 Seconds = FMath::RoundToInt32(FMath::Fmod(InQuest.TimeLimitSeconds, 60.0f));
		DescBuilder += FString::Printf(TEXT("\n\nTime Limit: %d:%02d"), Minutes, Seconds);
	}

	return FText::FromString(DescBuilder);
}

// ============================================================================
// Private: Quest Lookup
// ============================================================================

FUWGeneratedQuest* UUWQuestGeneratorSubsystem::FindAvailableQuest(const FGuid& InQuestId)
{
	for (FUWGeneratedQuest& Quest : AvailableQuests)
	{
		if (Quest.QuestId == InQuestId)
		{
			return &Quest;
		}
	}
	return nullptr;
}

FUWGeneratedQuest* UUWQuestGeneratorSubsystem::FindActiveQuest(const FGuid& InQuestId)
{
	for (FUWGeneratedQuest& Quest : ActiveQuests)
	{
		if (Quest.QuestId == InQuestId)
		{
			return &Quest;
		}
	}
	return nullptr;
}

const FUWGeneratedQuest* UUWQuestGeneratorSubsystem::FindQuestInternal(const FGuid& InQuestId) const
{
	for (const FUWGeneratedQuest& Quest : AvailableQuests)
	{
		if (Quest.QuestId == InQuestId)
		{
			return &Quest;
		}
	}
	for (const FUWGeneratedQuest& Quest : ActiveQuests)
	{
		if (Quest.QuestId == InQuestId)
		{
			return &Quest;
		}
	}
	return nullptr;
}

bool UUWQuestGeneratorSubsystem::IsQuestIdInUse(const FGuid& InQuestId) const
{
	return FindQuestInternal(InQuestId) != nullptr;
}

// ============================================================================
// Private: Quest State Transitions
// ============================================================================

void UUWQuestGeneratorSubsystem::CompleteQuest(FUWGeneratedQuest& InQuest)
{
	const FGuid QuestId = InQuest.QuestId;
	const FText QuestName = InQuest.QuestName;

	InQuest.CurrentState = UWTags::QuestState_Completed;
	CompletedQuestIds.Add(QuestId);

	UE_LOG(LogUWProgression, Log,
		TEXT("UWQuestGeneratorSubsystem: Quest COMPLETED — '%s' (ID=%s, XP=%.0f, Rewards=%d)"),
		*QuestName.ToString(), *QuestId.ToString(),
		InQuest.XPReward, InQuest.Rewards.Num());

	OnQuestCompleted.Broadcast(QuestId);

	// Remove from active pool
	ActiveQuests.RemoveAll([&QuestId](const FUWGeneratedQuest& Q)
	{
		return Q.QuestId == QuestId;
	});
}

void UUWQuestGeneratorSubsystem::FailQuest(FUWGeneratedQuest& InQuest)
{
	const FGuid QuestId = InQuest.QuestId;
	const FText QuestName = InQuest.QuestName;

	InQuest.CurrentState = UWTags::QuestState_Failed;

	UE_LOG(LogUWProgression, Log,
		TEXT("UWQuestGeneratorSubsystem: Quest FAILED — '%s' (ID=%s)"),
		*QuestName.ToString(), *QuestId.ToString());

	OnQuestFailed.Broadcast(QuestId);

	// Remove from active pool
	ActiveQuests.RemoveAll([&QuestId](const FUWGeneratedQuest& Q)
	{
		return Q.QuestId == QuestId;
	});
}
