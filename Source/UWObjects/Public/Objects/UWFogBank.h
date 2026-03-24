// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWZone.h"
#include "UWFogBank.generated.h"

class UPostProcessComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWFogBankDelegate, AUWFogBank*, FogBank, AActor*, Actor);

/**
 * UWFogBank - Visibility-reducing volume primitive.
 * Reduces AI perception range for actors inside, applies a visual fog
 * post-process, and sends signals when actors enter/exit.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWFogBank : public AUWZone
{
	GENERATED_BODY()

public:
	AUWFogBank();

	// ========== Components ==========

	/** Post-process component for fog visual */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPostProcessComponent> FogPostProcess;

	// ========== Settings ==========

	/** Fog density (0 = clear, 1 = opaque) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FogBank|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FogDensity = 0.7f;

	/** Color of the fog */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FogBank|Settings")
	FLinearColor FogColor = FLinearColor(0.5f, 0.5f, 0.5f, 1.0f);

	/** Maximum visibility range inside the fog (units) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FogBank|Settings", meta = (ClampMin = "0.0"))
	float VisibilityRange = 500.0f;

	/** If true, blocks AI perception for actors inside the fog */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FogBank|Settings")
	bool bBlocksAIPerception = true;

	/** AI sight radius multiplier while in the fog (0 = blind, 1 = normal) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FogBank|Settings", meta = (EditCondition = "bBlocksAIPerception", ClampMin = "0.0", ClampMax = "1.0"))
	float AISightMultiplier = 0.3f;

	// ========== Events ==========

	/** Called when an actor enters the fog */
	UPROPERTY(BlueprintAssignable, Category = "UW FogBank|Events")
	FUWFogBankDelegate OnActorEnteredFog;

	/** Called when an actor exits the fog */
	UPROPERTY(BlueprintAssignable, Category = "UW FogBank|Events")
	FUWFogBankDelegate OnActorExitedFog;

	// ========== State ==========

	/** Get all actors currently in the fog */
	UFUNCTION(BlueprintPure, Category = "UW FogBank|State")
	TArray<AActor*> GetActorsInFog() const;

	/** Get number of actors in fog */
	UFUNCTION(BlueprintPure, Category = "UW FogBank|State")
	int32 GetActorCountInFog() const { return ActorsInFog.Num(); }

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Blueprint event when actor enters fog */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW FogBank|Events", meta = (DisplayName = "On Actor Entered Fog"))
	void K2_OnActorEnteredFog(AActor* Actor);

	/** Blueprint event when actor exits fog */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW FogBank|Events", meta = (DisplayName = "On Actor Exited Fog"))
	void K2_OnActorExitedFog(AActor* Actor);

private:
	/** Actors currently in the fog with their original AI sight radius */
	TMap<TWeakObjectPtr<AActor>, float> ActorsInFog;

	UFUNCTION()
	void HandleActorEntered(AUWZone* Zone, AActor* Actor);

	UFUNCTION()
	void HandleActorExited(AUWZone* Zone, AActor* Actor);

	/** Reduce AI perception for an actor */
	void ApplyFogToActor(AActor* Actor);

	/** Restore AI perception for an actor */
	void RemoveFogFromActor(AActor* Actor);

	/** Remove fog effects from all tracked actors */
	void RemoveFogFromAll();

	/** Update the post-process settings based on fog parameters */
	void UpdatePostProcessSettings();
};
