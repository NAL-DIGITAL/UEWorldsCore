// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "Quest/UWQuestTypes.h"
#include "UWQuestGenerator.generated.h"

class AUWCharacter;
class UUWQuestData;
class UUWQuestTemplateData;

/**
 * UWQuestGeneratorSubsystem - World subsystem for procedural quest generation.
 * Manages quest templates and generates randomized quest instances from them.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWQuestGeneratorSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/**
	 * Generate a quest from registered templates.
	 * Filters templates by QuestType and Difficulty, picks one at random, and instantiates it.
	 * @param QuestType Tag to filter templates by type (e.g., Quest.Fetch, Quest.Kill)
	 * @param Difficulty Desired difficulty level
	 * @param ForPlayer The player the quest is generated for (may influence objective selection)
	 * @return Generated quest data, or nullptr if no matching template found
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest")
	UUWQuestData* GenerateQuest(FGameplayTag QuestType, int32 Difficulty, AUWCharacter* ForPlayer);

	/**
	 * Register a pool of quest templates for generation.
	 * Templates are appended to the existing pool.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest")
	void RegisterTemplatePool(const TArray<UUWQuestTemplateData*>& Templates);

protected:
	/** All registered quest templates */
	UPROPERTY()
	TArray<TObjectPtr<UUWQuestTemplateData>> AllTemplates;

	/** Generated quests (outer objects, kept alive by UPROPERTY) */
	UPROPERTY()
	TArray<TObjectPtr<UUWQuestData>> GeneratedQuests;

	/** Filter templates matching the given type and difficulty */
	TArray<UUWQuestTemplateData*> FilterTemplates(FGameplayTag QuestType, int32 Difficulty) const;

	/** Instantiate a quest from a template with randomized parameters */
	UUWQuestData* InstantiateTemplate(UUWQuestTemplateData* Template, int32 Difficulty, AUWCharacter* Player);
};
