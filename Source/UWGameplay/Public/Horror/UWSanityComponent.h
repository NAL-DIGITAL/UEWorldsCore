// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWSanityComponent.generated.h"

/**
 * Tiered sanity state — Amnesia-inspired visual/behavioral tiers.
 * Stable → Uneasy → Disturbed → Panicking → Broken
 */
UENUM(BlueprintType)
enum class EUWSanityState : uint8
{
	Stable,      // 80-100%
	Uneasy,      // 60-80%
	Disturbed,   // 40-60%
	Panicking,   // 20-40%
	Broken       // 0-20%
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSanityChangedDelegate, float, NewSanity, float, OldSanity);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWPanicStartedDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWPanicEndedDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWSanityDepletedDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSanityStateChangedDelegate, EUWSanityState, NewState, EUWSanityState, OldState);

/**
 * Tracks player sanity — decreases in darkness/danger, affects visuals/behavior.
 * Timer-based updates: darkness causes decay, safe zones cause recovery.
 * Fires events at critical thresholds (panic, depletion).
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWSanityComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWSanityComponent();

	// ========== Properties ==========

	/** Maximum sanity value */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Sanity", meta = (ClampMin = "1.0"))
	float MaxSanity = 100.0f;

	/** Current sanity (replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentSanity, BlueprintReadOnly, Category = "UW|Sanity")
	float CurrentSanity = 100.0f;

	/** Rate of sanity decay per second while in darkness */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Sanity", meta = (ClampMin = "0.0"))
	float SanityDecayRate = 1.0f;

	/** Rate of sanity recovery per second while in a safe zone */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Sanity", meta = (ClampMin = "0.0"))
	float SanityRecoveryRate = 0.5f;

	/** Sanity threshold below which visual distortion effects start */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Sanity", meta = (ClampMin = "0.0"))
	float DarknessSanityThreshold = 30.0f;

	/** Sanity threshold below which panic mode activates */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Sanity", meta = (ClampMin = "0.0"))
	float PanicThreshold = 15.0f;

	/** Whether the owner is currently in darkness */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Sanity")
	bool bIsInDarkness = false;

	/** Whether the owner is currently in a safe zone */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Sanity")
	bool bIsInSafeZone = false;

	/** Whether the owner is currently panicking (replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_bIsPanicking, BlueprintReadOnly, Category = "UW|Sanity")
	bool bIsPanicking = false;

	/** Interval in seconds between sanity update ticks */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Sanity", meta = (ClampMin = "0.05"))
	float DecayTimerInterval = 0.5f;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWSanityChangedDelegate OnSanityChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWPanicStartedDelegate OnPanicStarted;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWPanicEndedDelegate OnPanicEnded;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWSanityDepletedDelegate OnSanityDepleted;

	/** Fired when sanity state tier changes (e.g., Stable → Uneasy) */
	UPROPERTY(BlueprintAssignable, Category = "UW Horror|Events")
	FUWSanityStateChangedDelegate OnSanityStateChanged;

	// ========== Sanity State (Amnesia-inspired tiers) ==========

	/** Current qualitative sanity state derived from sanity percentage */
	UPROPERTY(BlueprintReadOnly, Category = "UW Horror|Sanity")
	EUWSanityState CurrentSanityState = EUWSanityState::Stable;

	/** Sanity percent at or above which state is Stable */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Horror|Sanity|Thresholds", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float UneasyThreshold = 80.0f;

	/** Sanity percent at or above which state is Uneasy (below UneasyThreshold) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Horror|Sanity|Thresholds", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float DisturbedThreshold = 60.0f;

	/** Sanity percent at or above which state is Disturbed (below DisturbedThreshold) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Horror|Sanity|Thresholds", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float PanickingThreshold = 40.0f;

	/** Sanity percent at or above which state is Panicking (below PanickingThreshold) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Horror|Sanity|Thresholds", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float BrokenThreshold = 20.0f;

	// ========== Functions ==========

	/** Get the current qualitative sanity state */
	UFUNCTION(BlueprintPure, Category = "UW Horror|Sanity")
	EUWSanityState GetSanityState() const;

	/** Modify sanity by Amount (positive to restore, negative to drain). Clamped to [0, MaxSanity]. */
	UFUNCTION(BlueprintCallable, Category = "UW|Sanity")
	void ModifySanity(float Amount);

	/** Set whether the owner is in darkness */
	UFUNCTION(BlueprintCallable, Category = "UW|Sanity")
	void SetInDarkness(bool bInDarkness);

	/** Set whether the owner is in a safe zone */
	UFUNCTION(BlueprintCallable, Category = "UW|Sanity")
	void SetInSafeZone(bool bInSafeZone);

	/** Get current sanity as a 0-1 percentage */
	UFUNCTION(BlueprintPure, Category = "UW|Sanity")
	float GetSanityPercent() const;

	/** Is the owner currently panicking? */
	UFUNCTION(BlueprintPure, Category = "UW|Sanity")
	bool IsPanicking() const;

	/** Reset sanity to MaxSanity */
	UFUNCTION(BlueprintCallable, Category = "UW|Sanity")
	void ResetSanity();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	/** Timer handle for the periodic sanity update */
	FTimerHandle SanityTimerHandle;

	/** Timer callback — calculates and applies sanity change based on current state */
	void UpdateSanity();

	/** Internal setter that handles clamping, events, and panic state transitions */
	void SetSanity(float NewSanity);

	/** Evaluate and update the qualitative sanity state tier */
	void UpdateSanityState();

	/** Replication callbacks */
	UFUNCTION()
	void OnRep_CurrentSanity();

	UFUNCTION()
	void OnRep_bIsPanicking();

	/** Previous sanity value for change detection in OnRep */
	float PreviousSanity = 100.0f;

	/** Previous panic state for detecting transitions in OnRep */
	bool bWasPanicking = false;

	/** Whether sanity has already been fully depleted (prevents repeated events) */
	bool bHasFiredDepleted = false;
};
