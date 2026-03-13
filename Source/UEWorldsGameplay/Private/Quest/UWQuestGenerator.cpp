// Copyright NALWorlds Team. All Rights Reserved.

#include "Quest/UWQuestGenerator.h"
#include "Quest/UWQuestTypes.h"
#include "Character/UWCharacter.h"
#include "UEWorldsGameplay.h"

UUWQuestData* UUWQuestGeneratorSubsystem::GenerateQuest(FGameplayTag QuestType, int32 Difficulty, AUWCharacter* ForPlayer)
{
	TArray<UUWQuestTemplateData*> Candidates = FilterTemplates(QuestType, Difficulty);

	if (Candidates.Num() == 0)
	{
		UE_LOG(LogUEWorldsGameplay, Warning, TEXT("UWQuestGenerator: No templates match QuestType=%s Difficulty=%d"),
			*QuestType.ToString(), Difficulty);
		return nullptr;
	}

	// Pick a random template
	const int32 Index = FMath::RandRange(0, Candidates.Num() - 1);
	UUWQuestTemplateData* ChosenTemplate = Candidates[Index];

	UUWQuestData* Quest = InstantiateTemplate(ChosenTemplate, Difficulty, ForPlayer);
	if (Quest)
	{
		GeneratedQuests.Add(Quest);

		UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWQuestGenerator: Generated quest %s (type=%s, difficulty=%d) from template %s"),
			*Quest->QuestID.ToString(), *QuestType.ToString(), Difficulty, *ChosenTemplate->GetName());
	}

	return Quest;
}

void UUWQuestGeneratorSubsystem::RegisterTemplatePool(const TArray<UUWQuestTemplateData*>& Templates)
{
	for (UUWQuestTemplateData* Template : Templates)
	{
		if (Template)
		{
			AllTemplates.AddUnique(Template);
		}
	}

	UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWQuestGenerator: Registered %d templates (total: %d)"),
		Templates.Num(), AllTemplates.Num());
}

TArray<UUWQuestTemplateData*> UUWQuestGeneratorSubsystem::FilterTemplates(FGameplayTag QuestType, int32 Difficulty) const
{
	TArray<UUWQuestTemplateData*> Result;

	for (const TObjectPtr<UUWQuestTemplateData>& TemplatePtr : AllTemplates)
	{
		UUWQuestTemplateData* Template = TemplatePtr.Get();
		if (!Template)
		{
			continue;
		}

		// Check quest type matches (if specified)
		if (QuestType.IsValid() && Template->QuestType.IsValid() && !Template->QuestType.MatchesTag(QuestType))
		{
			continue;
		}

		// Check difficulty is within template range
		if (Difficulty < Template->MinDifficulty || Difficulty > Template->MaxDifficulty)
		{
			continue;
		}

		Result.Add(Template);
	}

	return Result;
}

UUWQuestData* UUWQuestGeneratorSubsystem::InstantiateTemplate(UUWQuestTemplateData* Template, int32 Difficulty, AUWCharacter* Player)
{
	if (!Template)
	{
		return nullptr;
	}

	// Create a new quest data object owned by this subsystem
	UUWQuestData* Quest = NewObject<UUWQuestData>(this);

	// Generate a unique quest ID
	static int32 QuestCounter = 0;
	Quest->QuestID = FName(*FString::Printf(TEXT("Generated_%s_%d_%d"),
		*Template->QuestType.ToString(), Difficulty, ++QuestCounter));

	Quest->QuestType = Template->QuestType;
	Quest->Difficulty = Difficulty;
	Quest->QuestName = FText::Format(
		NSLOCTEXT("UWQuestGenerator", "GeneratedQuestName", "Quest: {0} (Lv.{1})"),
		FText::FromString(Template->QuestType.ToString()),
		FText::AsNumber(Difficulty));
	Quest->QuestDescription = FText::GetEmpty();

	// Instantiate objectives from template with randomized counts
	for (const FUWQuestObjectiveTemplate& ObjTemplate : Template->ObjectiveTemplates)
	{
		FUWQuestObjectiveTemplate Objective;
		Objective.Type = ObjTemplate.Type;
		Objective.DescriptionTemplate = ObjTemplate.DescriptionTemplate;
		Objective.TargetTag = ObjTemplate.TargetTag;
		Objective.RequiredWorldTags = ObjTemplate.RequiredWorldTags;

		// Randomize count within the template's range, scaled by difficulty
		const int32 BaseCount = FMath::RandRange(ObjTemplate.MinCount, ObjTemplate.MaxCount);
		const float DifficultyScale = 1.0f + (Difficulty - 1) * 0.25f;
		Objective.MinCount = FMath::Max(1, FMath::RoundToInt32(BaseCount * DifficultyScale));
		Objective.MaxCount = Objective.MinCount;

		Quest->Objectives.Add(Objective);
	}

	// Assign reward tags from template
	if (Template->PossibleRewards.Num() > 0)
	{
		// Pick a subset of rewards based on difficulty
		const int32 NumRewards = FMath::Clamp(Difficulty, 1, Template->PossibleRewards.Num());
		TArray<FGameplayTag> ShuffledRewards = Template->PossibleRewards;

		// Fisher-Yates shuffle
		for (int32 i = ShuffledRewards.Num() - 1; i > 0; i--)
		{
			const int32 j = FMath::RandRange(0, i);
			ShuffledRewards.Swap(i, j);
		}

		for (int32 i = 0; i < NumRewards; i++)
		{
			Quest->RewardTags.AddTag(ShuffledRewards[i]);
		}
	}

	return Quest;
}
