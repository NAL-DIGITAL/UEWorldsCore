// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "AI/UWPersonalityTypes.h"
#include "UWNPCTypes.h"
#include "UWAINPCData.generated.h"

class UBehaviorTree;
class URpaiComposerBehavior;
class UUWBrainModuleData;
class UUWNPCCombatProfile;
class UUWNPCSwarmConfig;
class UUWNPCLocomotionConfig;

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

	// --- Personality ---

	/** Default personality profile for this NPC type. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Personality")
	FUWPersonalityProfile DefaultPersonality;

	/** Whether to randomize personality spectra within ±Range on spawn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Personality")
	bool bRandomizePersonality = false;

	/** Max random deviation from default spectra values. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Personality",
		meta = (EditCondition = "bRandomizePersonality", ClampMin = "0.0", ClampMax = "0.3"))
	float PersonalityRandomRange = 0.1f;

	// --- Brain Modules ---

	/** Optional brain modules providing additional tactical rules and behaviors. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Brain")
	TArray<TObjectPtr<UUWBrainModuleData>> BrainModules;

	// --- NPC System Extension (Phase A) ---

	/** Movement type — determines nav system (NavMesh, Steering, or both) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|AI|Locomotion")
	EUWLocomotionType LocomotionType = EUWLocomotionType::Ground;

	/** Static mesh for Mass-layer ISM rendering (lower LOD visual) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|AI|Visual")
	TSoftObjectPtr<UStaticMesh> ISMStaticMesh;

	/** Combat behavior profile (optional — nullptr for non-combat NPCs) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|AI|Combat")
	TObjectPtr<UUWNPCCombatProfile> CombatProfile = nullptr;

	/** Group/swarm behavior config (optional — nullptr for solitary NPCs) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|AI|Group")
	TObjectPtr<UUWNPCSwarmConfig> SwarmConfig = nullptr;

	/** Flying/steering locomotion config (optional — nullptr uses defaults) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|AI|Locomotion")
	TObjectPtr<UUWNPCLocomotionConfig> LocomotionConfig = nullptr;
};
