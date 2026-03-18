// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWRpaiStateAdapter.generated.h"

class URpaiState;
class UUWAIPerceptionComponent;
class UUWAIMemoryComponent;

/**
 * State property names used to bridge UW systems into RPAI state.
 * These are the FName keys that goals/actions reference in their
 * state queries and mutators.
 */
namespace UWAIStateKeys
{
	// Perception
	inline const FName HasTarget          = TEXT("HasTarget");
	inline const FName TargetDistance      = TEXT("TargetDistance");
	inline const FName PerceivedEnemyCount = TEXT("PerceivedEnemyCount");

	// Combat & Health
	inline const FName HealthPercent      = TEXT("HealthPercent");
	inline const FName IsInCombat         = TEXT("IsInCombat");
	inline const FName ThreatLevel        = TEXT("ThreatLevel");

	// Navigation & Home
	inline const FName IsAtHome           = TEXT("IsAtHome");
	inline const FName HomeDistance        = TEXT("HomeDistance");
	inline const FName HasPatrolPath      = TEXT("HasPatrolPath");
	inline const FName PatrolIndex        = TEXT("PatrolIndex");

	// Alert state (0=Calm, 1=Suspicious, 2=Alert, 3=Combat)
	inline const FName AlertLevel         = TEXT("AlertLevel");

	// Target actor (stored as Object in RPAI state)
	inline const FName TargetActor        = TEXT("TargetActor");
	inline const FName TargetLocation     = TEXT("TargetLocation");
	inline const FName HomeLocation       = TEXT("HomeLocation");

	// Investigation
	inline const FName HasInvestigatePoint = TEXT("HasInvestigatePoint");
	inline const FName InvestigateLocation = TEXT("InvestigateLocation");

	// Personality Spectra
	inline const FName Stability        = TEXT("Stability");
	inline const FName Optimism         = TEXT("Optimism");
	inline const FName Sensitivity      = TEXT("Sensitivity");
	inline const FName Assertiveness    = TEXT("Assertiveness");
	inline const FName Discipline       = TEXT("Discipline");
	inline const FName RiskTolerance    = TEXT("RiskTolerance");
	inline const FName Warmth           = TEXT("Warmth");
	inline const FName PersonalityTrust = TEXT("PersonalityTrust");
	inline const FName Morality         = TEXT("Morality");

	// Emotion
	inline const FName DominantEmotion  = TEXT("DominantEmotion");
	inline const FName EmotionIntensity = TEXT("EmotionIntensity");

	// Opinion (about current target)
	inline const FName OpinionTrust     = TEXT("OpinionTrust");
	inline const FName OpinionRespect   = TEXT("OpinionRespect");
	inline const FName OpinionFear      = TEXT("OpinionFear");
	inline const FName OpinionAffection = TEXT("OpinionAffection");
	inline const FName OpinionRivalry   = TEXT("OpinionRivalry");

	// --- NPC System Extension (Phase A) ---

	// Combat profile state
	inline const FName IsInCover         = TEXT("IsInCover");
	inline const FName HasAmmo           = TEXT("HasAmmo");
	inline const FName CooldownReady     = TEXT("CooldownReady");
	inline const FName TargetInMeleeRange = TEXT("TargetInMeleeRange");
	inline const FName TargetInFireRange = TEXT("TargetInFireRange");

	// Group state
	inline const FName IsInGroup         = TEXT("IsInGroup");
	inline const FName GroupSize         = TEXT("GroupSize");
	inline const FName IsGroupLeader     = TEXT("IsGroupLeader");

	// Ally state
	inline const FName NearbyAllyCount   = TEXT("NearbyAllyCount");
	inline const FName LowestAllyHealth  = TEXT("LowestAllyHealth");

	// Boss state
	inline const FName IsBoss            = TEXT("IsBoss");
	inline const FName BossPhaseIndex    = TEXT("BossPhaseIndex");

	// Affordance
	inline const FName NearbyAffordanceCount = TEXT("NearbyAffordanceCount");
}

/**
 * UWRpaiStateAdapter - Syncs UW game state into RPAI planning state.
 *
 * Placed on the NPC pawn alongside perception/memory components.
 * Each tick reads from UW components and writes normalized properties
 * into the RPAI state, so goals and actions can query them without
 * knowing about UW's internal types.
 *
 * This is the bridge between UW's tag-driven event system and
 * RPAI's FName key-value state.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWAI_API UUWRpaiStateAdapter : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWRpaiStateAdapter();

	/** Distance threshold for "at home" check */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|State", meta = (ClampMin = "0.0"))
	float HomeRadius = 300.0f;

	/** Health threshold below which NPC wants to flee (0..1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|State", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FleeHealthThreshold = 0.2f;

	/** Home/spawn location — set on BeginPlay or manually */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|State")
	FVector HomeLocation = FVector::ZeroVector;

	/** Patrol waypoints (empty = no patrol) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|State")
	TArray<FVector> PatrolPoints;

	/** Update health percent from external source (character/GAS system). 0..1 range. */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|State")
	void SetHealthPercent(float Percent) { CachedHealthPercent = FMath::Clamp(Percent, 0.0f, 1.0f); }

	/**
	 * Write current UW state into the given RPAI state.
	 * Called by UWAIController each time the brain needs a fresh state snapshot.
	 */
	void SyncToRpaiState(URpaiState* State) const;

	/** Get the next patrol point and advance the index (wraps around) */
	FVector GetNextPatrolPoint();

	/** Get current patrol index */
	int32 GetPatrolIndex() const { return CurrentPatrolIndex; }

protected:
	virtual void BeginPlay() override;

private:
	int32 CurrentPatrolIndex = 0;
	float CachedHealthPercent = 1.0f;

	float GetOwnerHealthPercent() const;

	/** Calculate alert level from perception/memory state */
	int32 CalculateAlertLevel() const;
};
