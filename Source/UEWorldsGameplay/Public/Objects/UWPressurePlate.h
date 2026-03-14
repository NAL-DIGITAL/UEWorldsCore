// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWPressurePlate.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWPressurePlateDelegate, AUWPressurePlate*, PressurePlate);

/**
 * UWPressurePlate - Weight-activated plate primitive.
 * Triggers when actors stand on it, with weight threshold,
 * activation/deactivation delays, and actor class filtering.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWPressurePlate : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWPressurePlate();

	// ========== Components ==========

	/** Plate visual mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PlateMesh;

	/** Detection volume */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> DetectionBox;

	// ========== Settings ==========

	/** Weight required to activate (each valid actor contributes 1.0) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PressurePlate|Settings", meta = (ClampMin = "0.1"))
	float RequiredWeight = 1.0f;

	/** Delay before activation after weight threshold is met */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PressurePlate|Settings", meta = (ClampMin = "0.0"))
	float ActivationDelay = 0.0f;

	/** Delay before deactivation after weight drops below threshold */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PressurePlate|Settings", meta = (ClampMin = "0.0"))
	float DeactivationDelay = 0.0f;

	/** If set, only actors of this class (or subclass) count toward weight */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PressurePlate|Settings")
	TSubclassOf<AActor> RequiredActorClass;

	/** How far the plate mesh sinks when pressed (Z offset) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PressurePlate|Settings", meta = (ClampMin = "0.0"))
	float PressDepth = 5.0f;

	/** Speed of the press/release visual interpolation */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PressurePlate|Settings", meta = (ClampMin = "0.1"))
	float PressInterpSpeed = 8.0f;

	// ========== State ==========

	/** Is the plate currently pressed? */
	UPROPERTY(BlueprintReadOnly, Category = "UW PressurePlate|State", ReplicatedUsing = OnRep_IsPressed)
	bool bIsPressed = false;

	/** Current accumulated weight on the plate */
	UPROPERTY(BlueprintReadOnly, Category = "UW PressurePlate|State")
	float CurrentWeight = 0.0f;

	/** Is the plate pressed? */
	UFUNCTION(BlueprintPure, Category = "UW PressurePlate|State")
	bool IsPressed() const { return bIsPressed; }

	/** Get current weight on the plate */
	UFUNCTION(BlueprintPure, Category = "UW PressurePlate|State")
	float GetCurrentWeight() const { return CurrentWeight; }

	// ========== Events ==========

	/** Called when the plate is pressed */
	UPROPERTY(BlueprintAssignable, Category = "UW PressurePlate|Events")
	FUWPressurePlateDelegate OnPressed;

	/** Called when the plate is released */
	UPROPERTY(BlueprintAssignable, Category = "UW PressurePlate|Events")
	FUWPressurePlateDelegate OnPlateReleased;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW PressurePlate|Events", meta = (DisplayName = "On Plate Pressed"))
	void K2_OnPressed();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW PressurePlate|Events", meta = (DisplayName = "On Plate Released"))
	void K2_OnReleased();

	UFUNCTION()
	void OnRep_IsPressed();

	UFUNCTION()
	void OnOverlapBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnOverlapEnd(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

private:
	/** Actors currently overlapping the detection box */
	TArray<TWeakObjectPtr<AActor>> OverlappingActors;

	/** Initial location of the plate mesh (for sinking visual) */
	FVector InitialMeshLocation = FVector::ZeroVector;

	/** Current visual press offset (0 = up, 1 = fully down) */
	float CurrentPressAlpha = 0.0f;

	/** Timer handles for delayed activation/deactivation */
	FTimerHandle ActivationTimerHandle;
	FTimerHandle DeactivationTimerHandle;

	/** Recalculate weight from overlapping actors */
	void RecalculateWeight();

	/** Check weight threshold and update pressed state */
	void EvaluatePressedState();

	/** Actually press the plate (called immediately or after delay) */
	void DoPress();

	/** Actually release the plate (called immediately or after delay) */
	void DoRelease();

	/** Check if an actor passes the class filter */
	bool PassesActorFilter(AActor* Actor) const;

	/** Update the visual press offset */
	void UpdateVisual(float DeltaTime);
};
