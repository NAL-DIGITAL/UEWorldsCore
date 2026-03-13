// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWZone.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "UWWater.generated.h"

class AUWCharacter;

/**
 * UWWater - Water zone that applies buoyancy, swimming movement, and drowning.
 * Characters entering the zone switch to swimming mode with buoyancy force.
 * After BreathDuration expires, drowning damage is applied periodically.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWWater : public AUWZone
{
	GENERATED_BODY()

public:
	AUWWater();

	// ========== Network ==========

	/** Network optimization component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	// ========== Water Settings ==========

	/** Upward buoyancy force applied to characters in the water */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Water|Physics", meta = (ClampMin = "0.0"))
	float BuoyancyForce = 980.0f;

	/** Swimming speed override for characters in the water */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Water|Physics", meta = (ClampMin = "0.0"))
	float SwimSpeed = 300.0f;

	/** Direction and strength of water current */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Water|Physics")
	FVector CurrentDirection = FVector::ZeroVector;

	// ========== Drowning ==========

	/** How long a character can breathe underwater before drowning */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Water|Drowning", meta = (ClampMin = "0.0"))
	float BreathDuration = 30.0f;

	/** Damage per second while drowning */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Water|Drowning", meta = (ClampMin = "0.0"))
	float DrowningDamagePerSecond = 10.0f;

	// ========== Queries ==========

	/** Get remaining breath time for a character */
	UFUNCTION(BlueprintPure, Category = "UW Water|State")
	float GetRemainingBreath(AUWCharacter* Character) const;

	/** Is the character drowning? */
	UFUNCTION(BlueprintPure, Category = "UW Water|State")
	bool IsDrowning(AUWCharacter* Character) const;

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

	/** Per-character breath timers (elapsed time in water) */
	TMap<TWeakObjectPtr<AUWCharacter>, float> BreathTimers;

private:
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

	/** Apply drowning damage to a character */
	void ApplyDrowningDamage(AUWCharacter* Character, float DeltaTime);

	/** Set character to swimming mode */
	void EnterSwimming(AUWCharacter* Character);

	/** Restore character to walking mode */
	void ExitSwimming(AUWCharacter* Character);
};
