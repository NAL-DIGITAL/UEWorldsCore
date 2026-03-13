// Copyright NALWorlds Team. All Rights Reserved.

#include "Quest/UWQuestComponent.h"
#include "Quest/UWQuest.h"
#include "Character/UWCharacter.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWItem.h"
#include "Net/UnrealNetwork.h"
#include "UEWorldsGameplay.h"

UUWQuestComponent::UUWQuestComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UUWQuestComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UUWQuestComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UpdateQuestTimers(DeltaTime);

	// Update cooldowns
	TArray<FName> ExpiredCooldowns;
	for (auto& Pair : QuestCooldowns)
	{
		Pair.Value -= DeltaTime;
		if (Pair.Value <= 0.0f)
		{
			ExpiredCooldowns.Add(Pair.Key);
		}
	}
	for (const FName& ID : ExpiredCooldowns)
	{
		QuestCooldowns.Remove(ID);
	}
}

void UUWQuestComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWQuestComponent, ActiveQuests);
	DOREPLIFETIME(UUWQuestComponent, CompletedQuestIDs);
	DOREPLIFETIME(UUWQuestComponent, FailedQuestIDs);
}

// ========== Quest Management ==========

bool UUWQuestComponent::AcceptQuest(UUWQuest* Quest)
{
	if (!Quest)
	{
		return false;
	}

	if (!CanAcceptQuest(Quest))
	{
		return false;
	}

	// Create instance
	FUWQuestInstance Instance = CreateQuestInstance(Quest);
	Instance.State = EUWQuestState::Active;
	Instance.StartTime = GetWorld()->GetTimeSeconds();

	ActiveQuests.Add(Instance);

	// Auto-track if enabled
	if (bAutoTrackNewQuests && Quest->bAutoTrack)
	{
		SetTrackedQuest(Quest);
	}

	NotifyStateChanged(Quest, EUWQuestState::Active);
	K2_OnQuestAccepted(Quest);

	UE_LOG(LogUEWorldsGameplay, Log, TEXT("QuestComponent %s: Accepted quest %s"),
		*GetOwner()->GetName(), *Quest->DisplayName.ToString());

	return true;
}

bool UUWQuestComponent::AbandonQuest(UUWQuest* Quest)
{
	if (!Quest)
	{
		return false;
	}

	FUWQuestInstance* Instance = FindQuestInstance(Quest);
	if (!Instance || Instance->State != EUWQuestState::Active)
	{
		return false;
	}

	Instance->State = EUWQuestState::Abandoned;

	// Remove from active
	for (int32 i = ActiveQuests.Num() - 1; i >= 0; i--)
	{
		if (ActiveQuests[i].Quest == Quest)
		{
			ActiveQuests.RemoveAt(i);
			break;
		}
	}

	if (TrackedQuest == Quest)
	{
		TrackedQuest = nullptr;
	}

	NotifyStateChanged(Quest, EUWQuestState::Abandoned);

	UE_LOG(LogUEWorldsGameplay, Log, TEXT("QuestComponent %s: Abandoned quest %s"),
		*GetOwner()->GetName(), *Quest->DisplayName.ToString());

	return true;
}

bool UUWQuestComponent::CompleteQuest(UUWQuest* Quest)
{
	if (!Quest)
	{
		return false;
	}

	FUWQuestInstance* Instance = FindQuestInstance(Quest);
	if (!Instance || Instance->State != EUWQuestState::Active)
	{
		return false;
	}

	if (!AreAllRequiredObjectivesComplete(*Instance))
	{
		return false;
	}

	Instance->State = EUWQuestState::Completed;
	CompletedQuestIDs.AddUnique(Quest->QuestID);

	// Grant rewards
	GrantRewards(Quest->Rewards);

	// Check for bonus rewards (optional objectives)
	bool bAllOptionalComplete = true;
	for (const FUWObjectiveProgress& Progress : Instance->Objectives)
	{
		const FUWQuestObjective Objective = Quest->GetObjective(Progress.ObjectiveID);
		if (Objective.bOptional && !Progress.bCompleted)
		{
			bAllOptionalComplete = false;
			break;
		}
	}

	if (bAllOptionalComplete && Quest->BonusRewards.Experience > 0)
	{
		GrantRewards(Quest->BonusRewards);
	}

	// Remove from active
	for (int32 i = ActiveQuests.Num() - 1; i >= 0; i--)
	{
		if (ActiveQuests[i].Quest == Quest)
		{
			ActiveQuests.RemoveAt(i);
			break;
		}
	}

	if (TrackedQuest == Quest)
	{
		TrackedQuest = nullptr;
	}

	// Set cooldown for repeatable quests
	if (Quest->bRepeatable && Quest->RepeatCooldown > 0.0f)
	{
		QuestCooldowns.Add(Quest->QuestID, Quest->RepeatCooldown);
	}

	NotifyStateChanged(Quest, EUWQuestState::Completed);
	K2_OnQuestCompleted(Quest);

	// Auto-start next quest if any
	if (UUWQuest* NextQuest = Quest->NextQuest.Get())
	{
		AcceptQuest(NextQuest);
	}

	UE_LOG(LogUEWorldsGameplay, Log, TEXT("QuestComponent %s: Completed quest %s"),
		*GetOwner()->GetName(), *Quest->DisplayName.ToString());

	return true;
}

bool UUWQuestComponent::FailQuest(UUWQuest* Quest)
{
	if (!Quest)
	{
		return false;
	}

	FUWQuestInstance* Instance = FindQuestInstance(Quest);
	if (!Instance || Instance->State != EUWQuestState::Active)
	{
		return false;
	}

	Instance->State = EUWQuestState::Failed;
	FailedQuestIDs.AddUnique(Quest->QuestID);

	// Remove from active
	for (int32 i = ActiveQuests.Num() - 1; i >= 0; i--)
	{
		if (ActiveQuests[i].Quest == Quest)
		{
			ActiveQuests.RemoveAt(i);
			break;
		}
	}

	if (TrackedQuest == Quest)
	{
		TrackedQuest = nullptr;
	}

	NotifyStateChanged(Quest, EUWQuestState::Failed);
	K2_OnQuestFailed(Quest);

	UE_LOG(LogUEWorldsGameplay, Log, TEXT("QuestComponent %s: Failed quest %s"),
		*GetOwner()->GetName(), *Quest->DisplayName.ToString());

	return true;
}

// ========== Objective Progress ==========

void UUWQuestComponent::ReportObjectiveProgress(UUWQuest* Quest, FName ObjectiveID, int32 Amount)
{
	if (!Quest || Amount <= 0)
	{
		return;
	}

	FUWQuestInstance* Instance = FindQuestInstance(Quest);
	if (!Instance || Instance->State != EUWQuestState::Active)
	{
		return;
	}

	FUWObjectiveProgress* Progress = FindObjectiveProgress(*Instance, ObjectiveID);
	if (!Progress || Progress->bCompleted || Progress->bFailed)
	{
		return;
	}

	const FUWQuestObjective Objective = Quest->GetObjective(ObjectiveID);

	// Check prerequisites
	if (!AreObjectivePrerequisitesMet(*Instance, Objective))
	{
		return;
	}

	// Update progress
	const int32 OldCount = Progress->CurrentCount;
	Progress->CurrentCount = FMath::Min(Progress->CurrentCount + Amount, Objective.RequiredCount);

	if (Progress->CurrentCount != OldCount)
	{
		OnObjectiveProgress.Broadcast(this, Quest, ObjectiveID, Progress->CurrentCount);

		UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("QuestComponent %s: Objective %s progress %d/%d"),
			*GetOwner()->GetName(), *ObjectiveID.ToString(), Progress->CurrentCount, Objective.RequiredCount);

		// Check for completion
		if (Progress->CurrentCount >= Objective.RequiredCount)
		{
			Progress->bCompleted = true;
			K2_OnObjectiveCompleted(Quest, ObjectiveID);

			UE_LOG(LogUEWorldsGameplay, Log, TEXT("QuestComponent %s: Completed objective %s"),
				*GetOwner()->GetName(), *ObjectiveID.ToString());

			// Check quest completion
			CheckQuestCompletion(*Instance);
		}
	}
}

void UUWQuestComponent::SetObjectiveProgress(UUWQuest* Quest, FName ObjectiveID, int32 NewCount)
{
	if (!Quest)
	{
		return;
	}

	FUWQuestInstance* Instance = FindQuestInstance(Quest);
	if (!Instance || Instance->State != EUWQuestState::Active)
	{
		return;
	}

	FUWObjectiveProgress* Progress = FindObjectiveProgress(*Instance, ObjectiveID);
	if (!Progress || Progress->bCompleted || Progress->bFailed)
	{
		return;
	}

	const FUWQuestObjective Objective = Quest->GetObjective(ObjectiveID);
	Progress->CurrentCount = FMath::Clamp(NewCount, 0, Objective.RequiredCount);

	OnObjectiveProgress.Broadcast(this, Quest, ObjectiveID, Progress->CurrentCount);

	if (Progress->CurrentCount >= Objective.RequiredCount)
	{
		Progress->bCompleted = true;
		K2_OnObjectiveCompleted(Quest, ObjectiveID);
		CheckQuestCompletion(*Instance);
	}
}

void UUWQuestComponent::CompleteObjective(UUWQuest* Quest, FName ObjectiveID)
{
	if (!Quest)
	{
		return;
	}

	FUWQuestInstance* Instance = FindQuestInstance(Quest);
	if (!Instance || Instance->State != EUWQuestState::Active)
	{
		return;
	}

	FUWObjectiveProgress* Progress = FindObjectiveProgress(*Instance, ObjectiveID);
	if (!Progress || Progress->bCompleted)
	{
		return;
	}

	const FUWQuestObjective Objective = Quest->GetObjective(ObjectiveID);
	Progress->CurrentCount = Objective.RequiredCount;
	Progress->bCompleted = true;

	OnObjectiveProgress.Broadcast(this, Quest, ObjectiveID, Progress->CurrentCount);
	K2_OnObjectiveCompleted(Quest, ObjectiveID);

	CheckQuestCompletion(*Instance);
}

void UUWQuestComponent::FailObjective(UUWQuest* Quest, FName ObjectiveID)
{
	if (!Quest)
	{
		return;
	}

	FUWQuestInstance* Instance = FindQuestInstance(Quest);
	if (!Instance || Instance->State != EUWQuestState::Active)
	{
		return;
	}

	FUWObjectiveProgress* Progress = FindObjectiveProgress(*Instance, ObjectiveID);
	if (!Progress)
	{
		return;
	}

	Progress->bFailed = true;

	const FUWQuestObjective Objective = Quest->GetObjective(ObjectiveID);
	if (!Objective.bOptional)
	{
		// Fail quest if required objective failed
		FailQuest(Quest);
	}
}

void UUWQuestComponent::DiscoverObjective(UUWQuest* Quest, FName ObjectiveID)
{
	if (!Quest)
	{
		return;
	}

	FUWQuestInstance* Instance = FindQuestInstance(Quest);
	if (!Instance || Instance->State != EUWQuestState::Active)
	{
		return;
	}

	FUWObjectiveProgress* Progress = FindObjectiveProgress(*Instance, ObjectiveID);
	if (Progress)
	{
		Progress->bDiscovered = true;
	}
}

// ========== Generic Event Reporting ==========

void UUWQuestComponent::ReportKill(AActor* KilledActor)
{
	if (!KilledActor)
	{
		return;
	}

	FGameplayTagContainer ActorTags;
	if (IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(KilledActor))
	{
		TagInterface->GetOwnedGameplayTags(ActorTags);
	}

	for (FUWQuestInstance& Instance : ActiveQuests)
	{
		if (Instance.State != EUWQuestState::Active)
		{
			continue;
		}

		for (const FUWQuestObjective& Objective : Instance.Quest->Objectives)
		{
			if (Objective.Type != EUWObjectiveType::Kill)
			{
				continue;
			}

			bool bMatches = false;

			// Check class
			if (Objective.TargetClass.Get() && KilledActor->IsA(Objective.TargetClass.Get()))
			{
				bMatches = true;
			}

			// Check tags
			if (!bMatches && Objective.TargetTags.Num() > 0 && ActorTags.HasAny(Objective.TargetTags))
			{
				bMatches = true;
			}

			if (bMatches)
			{
				ReportObjectiveProgress(Instance.Quest, Objective.ObjectiveID, 1);
			}
		}
	}
}

void UUWQuestComponent::ReportItemCollected(UUWItem* Item, int32 Count)
{
	if (!Item || Count <= 0)
	{
		return;
	}

	for (FUWQuestInstance& Instance : ActiveQuests)
	{
		if (Instance.State != EUWQuestState::Active)
		{
			continue;
		}

		for (const FUWQuestObjective& Objective : Instance.Quest->Objectives)
		{
			if (Objective.Type != EUWObjectiveType::Collect)
			{
				continue;
			}

			if (Objective.TargetItem.Get() == Item)
			{
				ReportObjectiveProgress(Instance.Quest, Objective.ObjectiveID, Count);
			}
		}
	}
}

void UUWQuestComponent::ReportLocationReached(FGameplayTag LocationTag)
{
	if (!LocationTag.IsValid())
	{
		return;
	}

	for (FUWQuestInstance& Instance : ActiveQuests)
	{
		if (Instance.State != EUWQuestState::Active)
		{
			continue;
		}

		for (const FUWQuestObjective& Objective : Instance.Quest->Objectives)
		{
			if (Objective.Type != EUWObjectiveType::Location)
			{
				continue;
			}

			if (Objective.TargetLocation.MatchesTag(LocationTag))
			{
				CompleteObjective(Instance.Quest, Objective.ObjectiveID);
			}
		}
	}
}

void UUWQuestComponent::ReportInteraction(AActor* InteractedActor)
{
	if (!InteractedActor)
	{
		return;
	}

	FGameplayTagContainer ActorTags;
	if (IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(InteractedActor))
	{
		TagInterface->GetOwnedGameplayTags(ActorTags);
	}

	for (FUWQuestInstance& Instance : ActiveQuests)
	{
		if (Instance.State != EUWQuestState::Active)
		{
			continue;
		}

		for (const FUWQuestObjective& Objective : Instance.Quest->Objectives)
		{
			if (Objective.Type != EUWObjectiveType::Interact)
			{
				continue;
			}

			bool bMatches = false;

			if (Objective.TargetClass.Get() && InteractedActor->IsA(Objective.TargetClass.Get()))
			{
				bMatches = true;
			}

			if (!bMatches && Objective.TargetTags.Num() > 0 && ActorTags.HasAny(Objective.TargetTags))
			{
				bMatches = true;
			}

			if (bMatches)
			{
				ReportObjectiveProgress(Instance.Quest, Objective.ObjectiveID, 1);
			}
		}
	}
}

void UUWQuestComponent::ReportTalk(AActor* NPC)
{
	if (!NPC)
	{
		return;
	}

	FGameplayTagContainer ActorTags;
	if (IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(NPC))
	{
		TagInterface->GetOwnedGameplayTags(ActorTags);
	}

	for (FUWQuestInstance& Instance : ActiveQuests)
	{
		if (Instance.State != EUWQuestState::Active)
		{
			continue;
		}

		for (const FUWQuestObjective& Objective : Instance.Quest->Objectives)
		{
			if (Objective.Type != EUWObjectiveType::Talk)
			{
				continue;
			}

			bool bMatches = false;

			if (Objective.TargetClass.Get() && NPC->IsA(Objective.TargetClass.Get()))
			{
				bMatches = true;
			}

			if (!bMatches && Objective.TargetTags.Num() > 0 && ActorTags.HasAny(Objective.TargetTags))
			{
				bMatches = true;
			}

			if (bMatches)
			{
				CompleteObjective(Instance.Quest, Objective.ObjectiveID);
			}
		}
	}
}

// ========== State Queries ==========

TArray<FUWQuestInstance> UUWQuestComponent::GetActiveQuests() const
{
	return ActiveQuests;
}

TArray<UUWQuest*> UUWQuestComponent::GetCompletedQuests() const
{
	// Note: Would need asset manager to load quests by ID
	// For now, return empty (caller should track quests themselves)
	return TArray<UUWQuest*>();
}

FUWQuestInstance UUWQuestComponent::GetQuestInstance(UUWQuest* Quest) const
{
	if (const FUWQuestInstance* Instance = FindQuestInstance(Quest))
	{
		return *Instance;
	}
	return FUWQuestInstance();
}

FUWObjectiveProgress UUWQuestComponent::GetObjectiveProgress(UUWQuest* Quest, FName ObjectiveID) const
{
	if (const FUWQuestInstance* Instance = FindQuestInstance(Quest))
	{
		if (const FUWObjectiveProgress* Progress = FindObjectiveProgress(*Instance, ObjectiveID))
		{
			return *Progress;
		}
	}
	return FUWObjectiveProgress();
}

bool UUWQuestComponent::IsQuestActive(UUWQuest* Quest) const
{
	if (const FUWQuestInstance* Instance = FindQuestInstance(Quest))
	{
		return Instance->State == EUWQuestState::Active;
	}
	return false;
}

bool UUWQuestComponent::IsQuestCompleted(UUWQuest* Quest) const
{
	return Quest && CompletedQuestIDs.Contains(Quest->QuestID);
}

bool UUWQuestComponent::CanAcceptQuest(UUWQuest* Quest) const
{
	if (!Quest)
	{
		return false;
	}

	// Check max active
	if (MaxActiveQuests > 0 && ActiveQuests.Num() >= MaxActiveQuests)
	{
		return false;
	}

	// Check if already active
	if (IsQuestActive(Quest))
	{
		return false;
	}

	// Check if completed (and not repeatable)
	if (IsQuestCompleted(Quest) && !Quest->bRepeatable)
	{
		return false;
	}

	// Check cooldown for repeatable
	if (Quest->bRepeatable && QuestCooldowns.Contains(Quest->QuestID))
	{
		return false;
	}

	// Check prerequisites
	for (const TSoftObjectPtr<UUWQuest>& PrereqPtr : Quest->Requirements.RequiredQuests)
	{
		if (UUWQuest* Prereq = PrereqPtr.Get())
		{
			if (!IsQuestCompleted(Prereq))
			{
				return false;
			}
		}
	}

	// Check other requirements
	return Quest->CanStart(GetOwner());
}

bool UUWQuestComponent::IsQuestReadyToComplete(UUWQuest* Quest) const
{
	if (const FUWQuestInstance* Instance = FindQuestInstance(Quest))
	{
		return Instance->State == EUWQuestState::Active && AreAllRequiredObjectivesComplete(*Instance);
	}
	return false;
}

// ========== Tracking ==========

void UUWQuestComponent::SetTrackedQuest(UUWQuest* Quest)
{
	if (Quest && IsQuestActive(Quest))
	{
		TrackedQuest = Quest;
	}
	else
	{
		TrackedQuest = nullptr;
	}
}

// ========== Internal ==========

void UUWQuestComponent::GrantRewards(const FUWQuestReward& Rewards)
{
	AUWCharacter* Character = Cast<AUWCharacter>(GetOwner());

	// Grant experience (via metric)
	if (Rewards.Experience > 0 && Character)
	{
		Character->ModifyMetric(FName("Experience"), Rewards.Experience, nullptr, false);
	}

	// Grant currency (via metric)
	if (Rewards.Currency > 0 && Character)
	{
		Character->ModifyMetric(FName("Currency"), Rewards.Currency, nullptr, false);
	}

	// Grant items
	if (Rewards.Items.Num() > 0)
	{
		if (UUWInventoryComponent* Inventory = GetOwner()->FindComponentByClass<UUWInventoryComponent>())
		{
			for (const auto& Pair : Rewards.Items)
			{
				if (UUWItem* Item = Pair.Key.Get())
				{
					Inventory->AddItem(Item, Pair.Value);
				}
			}
		}
	}

	// Grant metric rewards
	if (Character)
	{
		for (const auto& Pair : Rewards.MetricRewards)
		{
			Character->ModifyMetric(Pair.Key, Pair.Value, nullptr, false);
		}
	}

	OnRewardsGranted.Broadcast(this, Rewards);

	UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("QuestComponent %s: Granted rewards (XP: %d, Currency: %d)"),
		*GetOwner()->GetName(), Rewards.Experience, Rewards.Currency);
}

bool UUWQuestComponent::AreAllRequiredObjectivesComplete(const FUWQuestInstance& Instance) const
{
	if (!Instance.Quest)
	{
		return false;
	}

	for (const FUWQuestObjective& Objective : Instance.Quest->Objectives)
	{
		if (Objective.bOptional)
		{
			continue;
		}

		const FUWObjectiveProgress* Progress = FindObjectiveProgress(Instance, Objective.ObjectiveID);
		if (!Progress || !Progress->bCompleted)
		{
			return false;
		}
	}

	return true;
}

bool UUWQuestComponent::AreObjectivePrerequisitesMet(const FUWQuestInstance& Instance, const FUWQuestObjective& Objective) const
{
	for (const FName& PrereqID : Objective.Prerequisites)
	{
		const FUWObjectiveProgress* PrereqProgress = FindObjectiveProgress(Instance, PrereqID);
		if (!PrereqProgress || !PrereqProgress->bCompleted)
		{
			return false;
		}
	}
	return true;
}

FUWQuestInstance* UUWQuestComponent::FindQuestInstance(UUWQuest* Quest)
{
	for (FUWQuestInstance& Instance : ActiveQuests)
	{
		if (Instance.Quest == Quest)
		{
			return &Instance;
		}
	}
	return nullptr;
}

const FUWQuestInstance* UUWQuestComponent::FindQuestInstance(UUWQuest* Quest) const
{
	for (const FUWQuestInstance& Instance : ActiveQuests)
	{
		if (Instance.Quest == Quest)
		{
			return &Instance;
		}
	}
	return nullptr;
}

FUWObjectiveProgress* UUWQuestComponent::FindObjectiveProgress(FUWQuestInstance& Instance, FName ObjectiveID)
{
	for (FUWObjectiveProgress& Progress : Instance.Objectives)
	{
		if (Progress.ObjectiveID == ObjectiveID)
		{
			return &Progress;
		}
	}
	return nullptr;
}

const FUWObjectiveProgress* UUWQuestComponent::FindObjectiveProgress(const FUWQuestInstance& Instance, FName ObjectiveID) const
{
	for (const FUWObjectiveProgress& Progress : Instance.Objectives)
	{
		if (Progress.ObjectiveID == ObjectiveID)
		{
			return &Progress;
		}
	}
	return nullptr;
}

FUWQuestInstance UUWQuestComponent::CreateQuestInstance(UUWQuest* Quest) const
{
	FUWQuestInstance Instance;
	Instance.Quest = Quest;
	Instance.State = EUWQuestState::NotStarted;
	Instance.TimeRemaining = Quest->TimeLimit;
	Instance.CurrentStage = 0;

	// Initialize objective progress
	for (const FUWQuestObjective& Objective : Quest->Objectives)
	{
		FUWObjectiveProgress Progress;
		Progress.ObjectiveID = Objective.ObjectiveID;
		Progress.CurrentCount = 0;
		Progress.bCompleted = false;
		Progress.bFailed = false;
		Progress.bDiscovered = !Objective.bHidden;
		Progress.TimeRemaining = Objective.TimeLimit;

		Instance.Objectives.Add(Progress);
	}

	return Instance;
}

void UUWQuestComponent::UpdateQuestTimers(float DeltaTime)
{
	for (FUWQuestInstance& Instance : ActiveQuests)
	{
		if (Instance.State != EUWQuestState::Active)
		{
			continue;
		}

		// Update quest timer
		if (Instance.Quest->TimeLimit > 0.0f)
		{
			Instance.TimeRemaining -= DeltaTime;
			if (Instance.TimeRemaining <= 0.0f && Instance.Quest->bFailOnTimeout)
			{
				FailQuest(Instance.Quest);
				continue;
			}
		}

		// Update objective timers
		for (FUWObjectiveProgress& Progress : Instance.Objectives)
		{
			if (Progress.bCompleted || Progress.bFailed)
			{
				continue;
			}

			const FUWQuestObjective Objective = Instance.Quest->GetObjective(Progress.ObjectiveID);
			if (Objective.TimeLimit > 0.0f)
			{
				Progress.TimeRemaining -= DeltaTime;
				if (Progress.TimeRemaining <= 0.0f)
				{
					FailObjective(Instance.Quest, Progress.ObjectiveID);
				}
			}
		}
	}
}

void UUWQuestComponent::CheckQuestCompletion(FUWQuestInstance& Instance)
{
	if (AreAllRequiredObjectivesComplete(Instance))
	{
		// Auto-complete if quest doesn't require turn-in
		if (!Instance.Quest->TurnInNPC.Get())
		{
			CompleteQuest(Instance.Quest);
		}
	}
}

void UUWQuestComponent::NotifyStateChanged(UUWQuest* Quest, EUWQuestState NewState)
{
	OnQuestStateChanged.Broadcast(this, Quest, NewState);
}

void UUWQuestComponent::OnRep_ActiveQuests()
{
	// Quests replicated
}
