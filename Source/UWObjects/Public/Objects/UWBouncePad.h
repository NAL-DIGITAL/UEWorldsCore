// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "UWBouncePad.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class UCurveFloat;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWBouncePadLaunchedDelegate, AUWBouncePad*, BouncePad, AActor*, LaunchedActor);

/**
 * UWBouncePad - Launches any character/pawn upward when they step on it.
 * Supports configurable launch velocity, cooldown, and optional curve-based launch profiles.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWBouncePad : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWBouncePad();

	// ========== Components ==========

	/** Network optimization component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	/** Visual mesh for the bounce pad */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PadMesh;

	/** Collision volume that triggers the launch */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> LaunchCollision;

	// ========== Settings ==========

	/** Velocity applied to launched actors */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW BouncePad|Settings")
	FVector LaunchVelocity = FVector(0.0f, 0.0f, 1500.0f);

	/** If true, overrides actor velocity entirely. If false, adds to existing velocity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW BouncePad|Settings")
	bool bOverrideVelocity = false;

	/** If true, only ACharacter-derived actors are launched */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW BouncePad|Settings")
	bool bOnlyAffectCharacters = false;

	/** Minimum time between launches for the same actor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW BouncePad|Settings", meta = (ClampMin = "0.0"))
	float CooldownTime = 0.2f;

	/** Optional curve to scale launch velocity over time (X = 0..1, Y = multiplier) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW BouncePad|Settings")
	TObjectPtr<UCurveFloat> LaunchCurve;

	// ========== State ==========

	/** Whether the pad is currently on cooldown */
	UPROPERTY(BlueprintReadOnly, Category = "UW BouncePad|State", ReplicatedUsing = OnRep_IsOnCooldown)
	bool bIsOnCooldown = false;

	// ========== Events ==========

	/** Called when an actor is launched */
	UPROPERTY(BlueprintAssignable, Category = "UW BouncePad|Events")
	FUWBouncePadLaunchedDelegate OnActorLaunched;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event when an actor is launched */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW BouncePad|Events", meta = (DisplayName = "On Actor Launched"))
	void K2_OnActorLaunched(AActor* LaunchedActor);

	/** Blueprint event hook for VFX/SFX on launch */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW BouncePad|Events", meta = (DisplayName = "Play Launch Effect"))
	void K2_PlayLaunchEffect();

	UFUNCTION()
	void OnRep_IsOnCooldown();

	UFUNCTION()
	void OnOverlapBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

private:
	/** Timestamp of last launch for cooldown tracking */
	float LastLaunchTime = -100.0f;

	/** Timer handle for cooldown reset */
	FTimerHandle CooldownTimerHandle;

	/** Attempt to launch the given actor */
	void TryLaunchActor(AActor* Actor);

	/** Reset cooldown state */
	void ResetCooldown();
};
