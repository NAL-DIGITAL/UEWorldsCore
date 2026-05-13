// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "GameplayTagContainer.h"
#include "Quest/UWQuestTypes.h"
#include "UWQuestObjectiveAssembler.generated.h"

class AActor;

/**
 * UUWQuestObjectiveAssembler — pure helper that builds FUWQuestObjective
 * structs from generator-friendly inputs.
 *
 * All Build* methods return objectives compatible with the existing
 * UUWQuestComponent runtime; UUWQuestGenSubsystem composes these into a
 * FUWGenQuest.
 *
 * Available as a UObject for Blueprint use and as static helpers for C++.
 */
UCLASS(BlueprintType)
class UWPROGRESSION_API UUWQuestObjectiveAssembler : public UObject
{
	GENERATED_BODY()

public:
	/**
	 * Build a "Kill N of <EnemyType>" objective.
	 * @param EnemyType  Tag-style identifier ("UW.Unit.Wolf") or plain name
	 * @param Count      How many to kill (clamped >= 1)
	 * @param RegionTag  Optional location filter (e.g. UW.Region.Forest)
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Assembler")
	static FUWQuestObjective BuildKillObjective(FName EnemyType, int32 Count, FGameplayTag RegionTag);

	/**
	 * Build a "Collect N of <ItemTag>" objective.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Assembler")
	static FUWQuestObjective BuildGatherObjective(FName ItemTag, int32 Count);

	/**
	 * Build a "Deliver <ItemTag> to <TargetNPC>" objective.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Assembler")
	static FUWQuestObjective BuildDeliverObjective(FName ItemTag, AActor* TargetNPC);

	/**
	 * Build an "Escort <NPC> from Start to End" objective. Locations are stored
	 * as world-space FVector hints in CustomFloats fields for downstream use.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Assembler")
	static FUWQuestObjective BuildEscortObjective(AActor* NPC, FVector StartLoc, FVector EndLoc);

	/**
	 * Build an "Investigate <Target>" objective. Target may be an actor
	 * (interactable) or a region (location-based).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Assembler")
	static FUWQuestObjective BuildInvestigateObjective(AActor* Target);

	/**
	 * Build a "Defend <Target> for Seconds" objective. The defend duration is
	 * stored on TimeLimit.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Assembler")
	static FUWQuestObjective BuildDefendObjective(AActor* Target, float DurationSeconds);

	/**
	 * Build an "Explore <RegionTag>" objective.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Assembler")
	static FUWQuestObjective BuildExploreObjective(FGameplayTag RegionTag);

	/** Generate a unique objective ID (used internally). */
	static FName MakeObjectiveID(const FString& Prefix);
};
