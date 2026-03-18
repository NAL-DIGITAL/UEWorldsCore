// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UWBoostPad.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class UArrowComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWBoostPadActorBoostedDelegate, AActor*, BoostedActor, FVector, Direction);

/**
 * UWBoostPad - Speed boost volume that works for vehicles, characters, and physics actors.
 * Applies an impulse or sustained force in a configurable direction when actors overlap.
 * Per-actor cooldown prevents repeated boosting in rapid succession.
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWBoostPad : public AActor
{
	GENERATED_BODY()

public:
	AUWBoostPad();

	// ========== Components ==========

	/** Root scene component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Visual mesh for the boost pad */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PadMesh;

	/** Boost trigger volume */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> BoostVolume;

	/** Arrow showing the boost direction in the editor */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UArrowComponent> ArrowDirection;

	// ========== Settings ==========

	/** Force magnitude applied on boost */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW BoostPad|Settings", meta = (ClampMin = "100.0"))
	float BoostForce = 2000.0f;

	/** Custom boost direction (world space). If zero, uses actor forward. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW BoostPad|Settings")
	FVector BoostDirection = FVector::ZeroVector;

	/** If true, use the actor's forward vector as the boost direction */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW BoostPad|Settings")
	bool bUseForward = true;

	/** If true, adds to current velocity. If false, overrides it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW BoostPad|Settings")
	bool bAddToVelocity = true;

	/** Minimum time between boosts for the same actor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW BoostPad|Settings", meta = (ClampMin = "0.0"))
	float CooldownPerActor = 1.0f;

	/** Whether the boost pad is active */
	UPROPERTY(BlueprintReadOnly, Category = "UW BoostPad|State", ReplicatedUsing = OnRep_IsActive)
	bool bIsActive = true;

	/** Duration of sustained boost (0 = instant impulse, >0 = sustained force in seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW BoostPad|Settings", meta = (ClampMin = "0.0"))
	float BoostDuration = 0.0f;

	// ========== Functions ==========

	/** Set the active state of the boost pad */
	UFUNCTION(BlueprintCallable, Category = "UW BoostPad|Control")
	void SetActive(bool bNewActive);

	/** Is the boost pad active? */
	UFUNCTION(BlueprintPure, Category = "UW BoostPad|Query")
	bool IsActive() const { return bIsActive; }

	// ========== Events ==========

	/** Fired when an actor is boosted */
	UPROPERTY(BlueprintAssignable, Category = "UW BoostPad|Events")
	FUWBoostPadActorBoostedDelegate OnActorBoosted;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW BoostPad|Events", meta = (DisplayName = "On Actor Boosted"))
	void K2_OnActorBoosted(AActor* BoostedActor, FVector Direction);

	UFUNCTION()
	void OnRep_IsActive();

	UFUNCTION()
	void OnBoostVolumeBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

private:
	/** Per-actor cooldown timestamps. Key: actor, Value: world time when cooldown expires. */
	TMap<TWeakObjectPtr<AActor>, float> ActorCooldowns;

	/** Actors currently receiving sustained boost. Key: actor, Value: remaining boost time. */
	TMap<TWeakObjectPtr<AActor>, float> SustainedBoostActors;

	/** Get the effective boost direction in world space */
	FVector GetEffectiveBoostDirection() const;

	/** Check if an actor is on cooldown */
	bool IsActorOnCooldown(AActor* Actor) const;

	/** Apply a boost to an actor (instant or start sustained) */
	void ApplyBoostToActor(AActor* Actor);

	/** Apply sustained boost force to an actor for one frame */
	void ApplySustainedForce(AActor* Actor, float DeltaTime);

	/** Clean up expired cooldowns from the map */
	void CleanupExpiredCooldowns();
};
