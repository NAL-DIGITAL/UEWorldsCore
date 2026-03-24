// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWZone.h"
#include "UWWindColumn.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWWindColumnDelegate, AUWWindColumn*, Column, AActor*, Actor);

/**
 * UWWindColumn - Directional wind force zone.
 * Applies a configurable wind force to overlapping actors.
 * Can oscillate between directions and boost jump height.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWWindColumn : public AUWZone
{
	GENERATED_BODY()

public:
	AUWWindColumn();

	// ========== Settings ==========

	/** Direction of the wind force (world space) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW WindColumn|Settings")
	FVector WindDirection = FVector(0.0f, 0.0f, 1.0f);

	/** Strength of the wind force */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW WindColumn|Settings", meta = (ClampMin = "0.0"))
	float WindForce = 1500.0f;

	/** If true, wind oscillates between WindDirection and -WindDirection */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW WindColumn|Settings")
	bool bOscillating = false;

	/** Period of oscillation in seconds (full cycle) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW WindColumn|Settings", meta = (EditCondition = "bOscillating", ClampMin = "0.1"))
	float OscillationPeriod = 4.0f;

	/** If true, force is applied as a velocity override rather than additive */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW WindColumn|Settings")
	bool bOverrideVelocity = false;

	// ========== State ==========

	/** Get the current effective wind direction (accounts for oscillation) */
	UFUNCTION(BlueprintPure, Category = "UW WindColumn|State")
	FVector GetCurrentWindDirection() const;

	/** Get the current effective force vector */
	UFUNCTION(BlueprintPure, Category = "UW WindColumn|State")
	FVector GetCurrentWindForceVector() const;

	// ========== Events ==========

	/** Called when an actor enters the wind zone */
	UPROPERTY(BlueprintAssignable, Category = "UW WindColumn|Events")
	FUWWindColumnDelegate OnActorEnteredWind;

	/** Called when an actor exits the wind zone */
	UPROPERTY(BlueprintAssignable, Category = "UW WindColumn|Events")
	FUWWindColumnDelegate OnActorExitedWind;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Blueprint event when actor enters wind */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW WindColumn|Events", meta = (DisplayName = "On Actor Entered Wind"))
	void K2_OnActorEnteredWind(AActor* Actor);

	/** Blueprint event when actor exits wind */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW WindColumn|Events", meta = (DisplayName = "On Actor Exited Wind"))
	void K2_OnActorExitedWind(AActor* Actor);

private:
	/** Actors currently in the wind zone */
	TSet<TWeakObjectPtr<AActor>> WindAffectedActors;

	UFUNCTION()
	void HandleActorEntered(AUWZone* Zone, AActor* Actor);

	UFUNCTION()
	void HandleActorExited(AUWZone* Zone, AActor* Actor);

	/** Apply wind force to all affected actors */
	void ApplyWindForce(float DeltaTime);
};
