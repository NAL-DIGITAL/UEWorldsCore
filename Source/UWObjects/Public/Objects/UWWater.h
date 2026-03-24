// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWZone.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "Engine/Scene.h"
#include "UWWater.generated.h"

class AUWCharacter;
class UPostProcessComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWWaterActorDelegate, AUWWater*, WaterVolume, AActor*, Actor);

/**
 * UWWater - Water zone that applies buoyancy, swimming movement, and drowning.
 * Characters entering the zone switch to swimming mode with buoyancy force.
 * Supports underwater post-process effects, water currents, and oxygen-based drowning
 * via UWSurvivalStatsComponent integration.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWWater : public AUWZone
{
	GENERATED_BODY()

public:
	AUWWater();

	// ========== Network ==========

	/** Network optimization component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	// ========== Water Settings ==========

	/** Water density (affects buoyancy). 1.0 = freshwater, 1.025 = seawater */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Water|Physics", meta = (ClampMin = "0.1", ClampMax = "5.0"))
	float WaterDensity = 1.0f;

	/** Swimming speed override for characters in the water */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Water|Physics", meta = (ClampMin = "0.0"))
	float SwimSpeed = 300.0f;

	/** Upward buoyancy force applied to characters in the water */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Water|Physics", meta = (ClampMin = "0.0"))
	float BuoyancyForce = 980.0f;

	// ========== Current ==========

	/** Whether this water volume has currents */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Water|Current")
	bool bHasCurrents = false;

	/** Direction of the water current (normalized internally) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Water|Current", meta = (EditCondition = "bHasCurrents"))
	FVector CurrentDirection = FVector::ZeroVector;

	/** Strength of the water current (units/sec) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Water|Current", meta = (EditCondition = "bHasCurrents", ClampMin = "0.0"))
	float CurrentStrength = 100.0f;

	// ========== Underwater Effects ==========

	/** Whether to apply underwater post-process effects when fully submerged */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Water|Underwater")
	bool bApplyUnderwaterEffects = true;

	/** Fog color when underwater */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Water|Underwater", meta = (EditCondition = "bApplyUnderwaterEffects"))
	FLinearColor UnderwaterFogColor = FLinearColor(0.0f, 0.05f, 0.15f, 1.0f);

	/** Fog density when underwater */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Water|Underwater", meta = (EditCondition = "bApplyUnderwaterEffects", ClampMin = "0.0", ClampMax = "1.0"))
	float UnderwaterFogDensity = 0.05f;

	/** Optional post-process settings override for underwater. If left at defaults, uses fog color/density above. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Water|Underwater", meta = (EditCondition = "bApplyUnderwaterEffects"))
	FPostProcessSettings UnderwaterPostProcess;

	// ========== Drowning ==========

	/** How long a character can breathe underwater before drowning (legacy, used when no UWSurvivalStatsComponent) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Water|Drowning", meta = (ClampMin = "0.0"))
	float BreathDuration = 30.0f;

	/** Damage per second while drowning (legacy, used when no UWSurvivalStatsComponent) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Water|Drowning", meta = (ClampMin = "0.0"))
	float DrowningDamagePerSecond = 10.0f;

	/** Oxygen drain rate per second when submerged (applied to UWSurvivalStatsComponent) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Water|Drowning", meta = (ClampMin = "0.0"))
	float OxygenDrainRate = 2.0f;

	// ========== Queries ==========

	/** Get remaining breath time for a character */
	UFUNCTION(BlueprintPure, Category = "UW Water|State")
	float GetRemainingBreath(AUWCharacter* Character) const;

	/** Is the character drowning? */
	UFUNCTION(BlueprintPure, Category = "UW Water|State")
	bool IsDrowning(AUWCharacter* Character) const;

	/** Get the water surface Z height at a given XY position */
	UFUNCTION(BlueprintPure, Category = "UW Water|State")
	float GetWaterSurfaceZ(FVector Location) const;

	/** Check if an actor's center is fully below the water surface */
	UFUNCTION(BlueprintPure, Category = "UW Water|State")
	bool IsFullySubmerged(AActor* Actor) const;

	/** Calculate buoyancy force for an actor based on water density and submersion depth */
	UFUNCTION(BlueprintPure, Category = "UW Water|Physics")
	FVector GetBuoyancyForce(AActor* Actor) const;

	// ========== Events ==========

	/** Called when any actor enters this water volume */
	UPROPERTY(BlueprintAssignable, Category = "UW Water|Events")
	FUWWaterActorDelegate OnActorEnteredWater;

	/** Called when any actor exits this water volume */
	UPROPERTY(BlueprintAssignable, Category = "UW Water|Events")
	FUWWaterActorDelegate OnActorExitedWater;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Blueprint event when character enters water */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Water|Events", meta = (DisplayName = "On Character Entered Water"))
	void K2_OnCharacterEnteredWater(AUWCharacter* Character);

	/** Blueprint event when character exits water */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Water|Events", meta = (DisplayName = "On Character Exited Water"))
	void K2_OnCharacterExitedWater(AUWCharacter* Character);

	/** Blueprint event when character starts drowning */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Water|Events", meta = (DisplayName = "On Drowning Started"))
	void K2_OnDrowningStarted(AUWCharacter* Character);

	/** Blueprint event when character becomes fully submerged */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Water|Events", meta = (DisplayName = "On Character Submerged"))
	void K2_OnCharacterSubmerged(AUWCharacter* Character);

	/** Blueprint event when character surfaces from fully submerged */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Water|Events", meta = (DisplayName = "On Character Surfaced"))
	void K2_OnCharacterSurfaced(AUWCharacter* Character);

	/** Per-character breath timers (elapsed time in water) */
	TMap<TWeakObjectPtr<AUWCharacter>, float> BreathTimers;

	/** Per-character submersion tracking */
	TMap<TWeakObjectPtr<AUWCharacter>, bool> SubmersionState;

private:
	/** Underwater post-process component (created dynamically) */
	UPROPERTY()
	TObjectPtr<UPostProcessComponent> UnderwaterPostProcessComponent;

	/** Called when an actor enters the zone */
	UFUNCTION()
	void HandleActorEntered(AUWZone* Zone, AActor* Actor);

	/** Called when an actor exits the zone */
	UFUNCTION()
	void HandleActorExited(AUWZone* Zone, AActor* Actor);

	/** Timer handle for the water tick */
	FTimerHandle WaterTickHandle;

	/** Periodic tick for buoyancy, current, and drowning */
	void WaterTick();

	/** Apply buoyancy and current forces to a character */
	void ApplyWaterForces(AUWCharacter* Character, float DeltaTime);

	/** Apply drowning damage to a character (legacy path without UWSurvivalStatsComponent) */
	void ApplyDrowningDamage(AUWCharacter* Character, float DeltaTime);

	/** Update submersion state and underwater effects for a character */
	void UpdateSubmersionState(AUWCharacter* Character);

	/** Set character to swimming mode */
	void EnterSwimming(AUWCharacter* Character);

	/** Restore character to walking mode */
	void ExitSwimming(AUWCharacter* Character);

	/** Set up the underwater post-process component */
	void SetupUnderwaterPostProcess();
};
