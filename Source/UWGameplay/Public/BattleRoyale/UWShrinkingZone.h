// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UWShrinkingZone.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogUWBR, Log, All);

// ========== Delegates ==========
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnPhaseStarted, int32, PhaseIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWOnShrinkComplete);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnZoneDamageApplied, APlayerController*, Player, float, Damage);

/**
 * AUWShrinkingZone - Safe zone that shrinks over time, dealing damage to players outside.
 * Used by Battle Royale game mode. The zone shrinks in discrete phases, with a wait period
 * between each phase. Each phase picks a new target center (with random drift) and smaller radius.
 * Damage increases each phase via a configurable scale factor.
 */
UCLASS(BlueprintType)
class UWGAMEPLAY_API AUWShrinkingZone : public AActor
{
	GENERATED_BODY()

public:
	AUWShrinkingZone();

	// ========== Zone Configuration ==========

	/** Initial radius in UE units (500m = 50000) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Zone")
	float InitialRadius = 50000.0f;

	/** Final radius at the last phase in UE units (5m = 500) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Zone")
	float FinalRadius = 500.0f;

	/** Number of shrinking phases */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Zone", meta = (ClampMin = "1"))
	int32 NumPhases = 6;

	/** Duration of each shrink phase in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Zone", meta = (ClampMin = "1.0"))
	float PhaseDuration = 120.0f;

	/** Wait time between phases in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Zone", meta = (ClampMin = "0.0"))
	float PhaseWaitTime = 60.0f;

	/** Base damage per second when outside zone */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Zone", meta = (ClampMin = "0.0"))
	float DamagePerSecond = 5.0f;

	/** Damage multiplier per phase (compounding) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Zone", meta = (ClampMin = "1.0"))
	float DamageScalePerPhase = 1.5f;

	/** Maximum random offset for zone center drift per phase in UE units */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Zone", meta = (ClampMin = "0.0"))
	float ZoneCenterDriftMax = 5000.0f;

	// ========== Replicated State ==========

	/** Current center of the zone */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW|BattleRoyale|Zone")
	FVector CurrentCenter;

	/** Current radius of the zone */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW|BattleRoyale|Zone")
	float CurrentRadius;

	/** Target center the zone is shrinking toward */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW|BattleRoyale|Zone")
	FVector TargetCenter;

	/** Target radius the zone is shrinking toward */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW|BattleRoyale|Zone")
	float TargetRadius;

	/** Current phase index (0-based) */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW|BattleRoyale|Zone")
	int32 CurrentPhase = 0;

	/** Whether the zone is currently shrinking */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW|BattleRoyale|Zone")
	bool bIsShrinking = false;

	/** Time remaining in current phase or wait period */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW|BattleRoyale|Zone")
	float PhaseTimeRemaining = 0.0f;

	// ========== Functions ==========

	/** Begin the zone game — starts with phase 0 wait period */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|BattleRoyale|Zone")
	void StartGame();

	/** Force begin the next phase (calculate new center/radius and start shrinking) */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|BattleRoyale|Zone")
	void BeginNextPhase();

	/** Check if a world location is inside the current safe zone (2D check) */
	UFUNCTION(BlueprintPure, Category = "UW|BattleRoyale|Zone")
	bool IsInsideZone(const FVector& InLocation) const;

	/** Get distance outside the zone boundary (0 if inside) */
	UFUNCTION(BlueprintPure, Category = "UW|BattleRoyale|Zone")
	float GetDistanceOutsideZone(const FVector& InLocation) const;

	/** Get current damage per second at the current phase */
	UFUNCTION(BlueprintPure, Category = "UW|BattleRoyale|Zone")
	float GetCurrentDamage() const;

	// ========== Delegates ==========

	/** Fired when a new shrink phase starts */
	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|Zone|Events")
	FUWOnPhaseStarted OnPhaseStarted;

	/** Fired when the zone finishes shrinking for the current phase */
	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|Zone|Events")
	FUWOnShrinkComplete OnShrinkComplete;

	/** Fired each tick for each player that takes zone damage */
	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|Zone|Events")
	FUWOnZoneDamageApplied OnZoneDamageApplied;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	/** Root scene component */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;

	/** Accumulator for damage tick timing */
	float DamageTimer = 0.0f;

	/** Damage tick interval in seconds */
	static constexpr float DamageTickInterval = 1.0f;

	/** The center at the start of the current shrink (for lerp) */
	FVector ShrinkStartCenter;

	/** The radius at the start of the current shrink (for lerp) */
	float ShrinkStartRadius = 0.0f;

	/** Total time for the current shrink (cached PhaseDuration) */
	float ShrinkTotalTime = 0.0f;

	/** Elapsed time in the current shrink */
	float ShrinkElapsed = 0.0f;

	/** Whether the zone game has been started */
	bool bGameStarted = false;

	/** Whether we are in the wait period before a shrink */
	bool bInWaitPeriod = false;

	/** Apply damage to all players outside the zone */
	void ApplyZoneDamage(float DeltaTime);

	/** Calculate the radius for a given phase index */
	float CalculateRadiusForPhase(int32 InPhaseIndex) const;

	/** Calculate a drifted center within the target radius constraints */
	FVector CalculateDriftedCenter(const FVector& InCurrentCenter, float InTargetRadius) const;
};
