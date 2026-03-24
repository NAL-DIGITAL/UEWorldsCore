// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWZone.h"
#include "UWFreezeTrap.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWFreezeTrapDelegate, AUWFreezeTrap*, Trap, AActor*, Actor);

/**
 * UWFreezeTrap - Slow and freeze zone primitive.
 * Overlapping actors are progressively slowed. When slow builds up to the
 * freeze threshold, the actor is frozen (stunned) for a duration.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWFreezeTrap : public AUWZone
{
	GENERATED_BODY()

public:
	AUWFreezeTrap();

	// ========== Settings ==========

	/** Slow percentage applied (0.0 = no slow, 1.0 = full stop) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FreezeTrap|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SlowPercent = 0.5f;

	/** How fast slow builds up per second while in the zone (0-1 range per second) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FreezeTrap|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SlowBuildRate = 0.2f;

	/** Duration of freeze (stun) once threshold is reached (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FreezeTrap|Settings", meta = (ClampMin = "0.0"))
	float FreezeDuration = 2.0f;

	/** Slow accumulation threshold at which freeze triggers (0-1) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FreezeTrap|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FreezeThreshold = 1.0f;

	/** How fast slow decays per second when outside the zone */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FreezeTrap|Settings", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float SlowDecayRate = 0.3f;

	// ========== State ==========

	/** Get current slow accumulation for an actor (0-1) */
	UFUNCTION(BlueprintPure, Category = "UW FreezeTrap|State")
	float GetSlowAccumulation(AActor* Actor) const;

	/** Is the given actor currently frozen? */
	UFUNCTION(BlueprintPure, Category = "UW FreezeTrap|State")
	bool IsActorFrozen(AActor* Actor) const;

	// ========== Events ==========

	/** Called when an actor is frozen */
	UPROPERTY(BlueprintAssignable, Category = "UW FreezeTrap|Events")
	FUWFreezeTrapDelegate OnActorFrozen;

	/** Called when an actor thaws */
	UPROPERTY(BlueprintAssignable, Category = "UW FreezeTrap|Events")
	FUWFreezeTrapDelegate OnActorThawed;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Blueprint event when actor freezes */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW FreezeTrap|Events", meta = (DisplayName = "On Actor Frozen"))
	void K2_OnActorFrozen(AActor* Actor);

	/** Blueprint event when actor thaws */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW FreezeTrap|Events", meta = (DisplayName = "On Actor Thawed"))
	void K2_OnActorThawed(AActor* Actor);

private:
	/** Per-actor slow/freeze state */
	struct FSlowState
	{
		float Accumulation = 0.0f;
		bool bInZone = false;
		bool bFrozen = false;
		float FreezeTimeRemaining = 0.0f;
	};
	TMap<TWeakObjectPtr<AActor>, FSlowState> AffectedActors;

	UFUNCTION()
	void HandleActorEntered(AUWZone* Zone, AActor* Actor);

	UFUNCTION()
	void HandleActorExited(AUWZone* Zone, AActor* Actor);

	/** Update slow/freeze state for all tracked actors */
	void UpdateSlowAndFreeze(float DeltaTime);

	/** Apply movement slow to an actor */
	void ApplySlowToActor(AActor* Actor, float SlowFactor);

	/** Remove slow from an actor */
	void RemoveSlowFromActor(AActor* Actor);

	/** Freeze (stun) an actor */
	void FreezeActor(AActor* Actor);

	/** Thaw an actor */
	void ThawActor(AActor* Actor);
};
