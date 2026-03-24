// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWZone.h"
#include "UWQuicksand.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWQuicksandDelegate, AUWQuicksand*, Quicksand, AActor*, Actor, float, SinkDepth);

/**
 * UWQuicksand - Sinking hazard zone.
 * Actors that enter gradually sink. Movement slows as they sink deeper.
 * At maximum depth, damage is applied. Actors can struggle to escape.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWQuicksand : public AUWZone
{
	GENERATED_BODY()

public:
	AUWQuicksand();

	// ========== Settings ==========

	/** Speed at which actors sink (units per second) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quicksand|Settings", meta = (ClampMin = "0.0"))
	float SinkSpeed = 30.0f;

	/** Maximum sink depth before full submersion (units) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quicksand|Settings", meta = (ClampMin = "1.0"))
	float MaxSinkDepth = 200.0f;

	/** Force required to escape (movement input magnitude multiplied by this) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quicksand|Settings", meta = (ClampMin = "0.0"))
	float EscapeForceRequired = 500.0f;

	/** Damage per second at maximum sink depth */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quicksand|Settings", meta = (ClampMin = "0.0"))
	float DamageAtMaxDepth = 10.0f;

	/** Movement slow factor based on sink depth (0 = no slow at surface, 1 = full stop at max depth) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quicksand|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MaxSlowFactor = 0.9f;

	/** Damage type tag */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quicksand|Settings")
	FGameplayTag DamageTypeTag;

	// ========== State ==========

	/** Get current sink depth for an actor */
	UFUNCTION(BlueprintPure, Category = "UW Quicksand|State")
	float GetSinkDepth(AActor* Actor) const;

	/** Get sink percent (0-1) for an actor */
	UFUNCTION(BlueprintPure, Category = "UW Quicksand|State")
	float GetSinkPercent(AActor* Actor) const;

	// ========== Events ==========

	/** Called when an actor begins sinking */
	UPROPERTY(BlueprintAssignable, Category = "UW Quicksand|Events")
	FUWQuicksandDelegate OnActorSinking;

	/** Called when an actor reaches max depth */
	UPROPERTY(BlueprintAssignable, Category = "UW Quicksand|Events")
	FUWQuicksandDelegate OnActorSubmerged;

	/** Called when an actor escapes */
	UPROPERTY(BlueprintAssignable, Category = "UW Quicksand|Events")
	FUWQuicksandDelegate OnActorEscaped;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Blueprint event for sinking */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Quicksand|Events", meta = (DisplayName = "On Actor Sinking"))
	void K2_OnActorSinking(AActor* Actor, float Depth);

	/** Blueprint event for submersion */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Quicksand|Events", meta = (DisplayName = "On Actor Submerged"))
	void K2_OnActorSubmerged(AActor* Actor);

	/** Blueprint event for escape */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Quicksand|Events", meta = (DisplayName = "On Actor Escaped"))
	void K2_OnActorEscaped(AActor* Actor);

private:
	/** Per-actor sinking state */
	struct FSinkState
	{
		float CurrentDepth = 0.0f;
		FVector EntryLocation = FVector::ZeroVector;
		bool bSubmerged = false;
		float OriginalWalkSpeed = 600.0f;
	};
	TMap<TWeakObjectPtr<AActor>, FSinkState> SinkingActors;

	UFUNCTION()
	void HandleActorEntered(AUWZone* Zone, AActor* Actor);

	UFUNCTION()
	void HandleActorExited(AUWZone* Zone, AActor* Actor);

	/** Update sinking for all tracked actors */
	void UpdateSinking(float DeltaTime);

	/** Apply slow based on sink depth */
	void ApplySinkSlow(AActor* Actor, float SinkPercent, float OriginalSpeed);

	/** Restore movement speed */
	void RestoreMovement(AActor* Actor, float OriginalSpeed);

	/** Deal submersion damage */
	void DealSubmersionDamage(AActor* Actor, float DamageAmount);
};
