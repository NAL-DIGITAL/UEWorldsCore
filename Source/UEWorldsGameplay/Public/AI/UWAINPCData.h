// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UWAINPCData.generated.h"

class UBehaviorTree;

/**
 * UWAINPCData - Data asset defining NPC AI configuration.
 * Stores behavior tree, perception settings, and identity tags for AI characters.
 */
UCLASS(BlueprintType)
class UEWORLDSGAMEPLAY_API UUWAINPCData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Unique NPC identifier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI")
	FName NPCID;

	/** NPC archetype tag (e.g., NPC.Merchant, NPC.Guard) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI")
	FGameplayTag NPCType;

	/** Behavior tree to run for this NPC */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI")
	TObjectPtr<UBehaviorTree> BehaviorTree;

	/** Radius within which NPC perceives stimuli */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "0.0"))
	float PerceptionRadius = 1500.0f;

	/** Tags owned by this NPC for filtering and queries */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI")
	FGameplayTagContainer OwnedTags;
};
