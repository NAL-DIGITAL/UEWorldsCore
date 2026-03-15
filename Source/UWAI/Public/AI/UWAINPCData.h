// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UWAINPCData.generated.h"

class UBehaviorTree;
class URpaiComposerBehavior;

/**
 * UWAINPCData - Data asset defining NPC AI configuration.
 *
 * Stores the RPAI behavior (primary decision system), optional BT fallback,
 * perception settings, and identity tags for AI characters.
 *
 * NPC archetypes (Guard, Merchant, Monster, etc.) are defined by:
 * - NPCType tag — identity
 * - RpaiBehavior — GOAP goals/actions/planner config
 * - PerceptionRadius — how far stimuli reach this NPC
 * - OwnedTags — for filtering and queries
 */
UCLASS(BlueprintType)
class UWAI_API UUWAINPCData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Unique NPC identifier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Identity")
	FName NPCID;

	/** NPC archetype tag (e.g., UW.AI.NPC.Merchant, UW.AI.NPC.Guard) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Identity")
	FGameplayTag NPCType;

	/** Tags owned by this NPC for filtering and queries */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Identity")
	FGameplayTagContainer OwnedTags;

	// --- Decision System ---

	/** RPAI Composer Behavior — primary AI decision system (GOAP planner) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Behavior")
	TObjectPtr<URpaiComposerBehavior> RpaiBehavior;

	/** Fallback behavior tree (used if RpaiBehavior is null, or for hybrid BT+RPAI setups) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Behavior")
	TObjectPtr<UBehaviorTree> BehaviorTree;

	// --- Perception ---

	/** Radius within which NPC perceives stimuli */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Perception", meta = (ClampMin = "0.0"))
	float PerceptionRadius = 1500.0f;

	/** Time before forgetting a perceived actor (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Perception", meta = (ClampMin = "0.1"))
	float PerceptionForgetTime = 5.0f;

	/** Minimum stimulus strength to perceive (0..1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Perception", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PerceptionThreshold = 0.1f;

	// --- Navigation ---

	/** Home radius — how close is "at home" for the return home behavior */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Navigation", meta = (ClampMin = "0.0"))
	float HomeRadius = 300.0f;
};
