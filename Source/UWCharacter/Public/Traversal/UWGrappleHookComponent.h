// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWGrappleHookComponent.generated.h"

class UCableComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWGrappleStateDelegate, UUWGrappleHookComponent*, Component, AActor*, GrappleTarget);

/**
 * UUWGrappleHookComponent — Grapple hook mechanic for characters.
 *
 * Raycasts forward to find a valid grapple point (actor with tag UW.Traversal.GrapplePoint),
 * then launches the character toward it or enables swinging. Supports cooldown, prediction,
 * and visual cable rendering.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWCHARACTER_API UUWGrappleHookComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWGrappleHookComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	// ========== Settings ==========

	/** Maximum range of the grapple raycast */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|GrappleHook")
	float MaxRange = 3000.0f;

	/** Speed at which the character is pulled toward the grapple point */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|GrappleHook")
	float GrappleSpeed = 2000.0f;

	/** Speed at which the rope retracts when detaching */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|GrappleHook")
	float RetractSpeed = 1500.0f;

	/** Cooldown between grapple uses */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|GrappleHook", meta = (ClampMin = "0.0"))
	float CooldownTime = 2.0f;

	/** If true, the character can swing on the rope instead of being pulled directly */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|GrappleHook")
	bool bCanSwing = false;

	/** Distance at which the character auto-detaches from the grapple point */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|GrappleHook")
	float DetachDistance = 150.0f;

	/** Trace channel used for grapple raycast */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|GrappleHook")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility;

	// ========== State ==========

	/** Whether the character is currently grappling */
	UPROPERTY(ReplicatedUsing = OnRep_bIsGrappling, BlueprintReadOnly, Category = "UW|GrappleHook|State")
	bool bIsGrappling = false;

	/** The actor the grapple is attached to */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW|GrappleHook|State")
	TObjectPtr<AActor> GrappleTarget;

	// ========== Functions ==========

	/** Fire the grapple hook. Returns true if a valid target was found. */
	UFUNCTION(BlueprintCallable, Category = "UW|GrappleHook")
	bool FireGrapple();

	/** Detach from the current grapple point */
	UFUNCTION(BlueprintCallable, Category = "UW|GrappleHook")
	void Detach();

	/** Is the grapple currently on cooldown? */
	UFUNCTION(BlueprintPure, Category = "UW|GrappleHook")
	bool IsOnCooldown() const;

	UFUNCTION(BlueprintPure, Category = "UW|GrappleHook")
	bool IsGrappling() const { return bIsGrappling; }

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|GrappleHook|Events")
	FUWGrappleStateDelegate OnGrappleAttached;

	UPROPERTY(BlueprintAssignable, Category = "UW|GrappleHook|Events")
	FUWGrappleStateDelegate OnGrappleDetached;

	// ========== Server RPCs ==========

	UFUNCTION(Server, Reliable, WithValidation)
	void Server_FireGrapple(AActor* Target, FVector HitLocation);

	UFUNCTION(Server, Reliable, WithValidation)
	void Server_Detach();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_bIsGrappling();

private:
	/** Timestamp of last detach for cooldown */
	float LastDetachTime = -100.0f;

	/** World-space hit point on the grapple target */
	FVector GrappleHitPoint = FVector::ZeroVector;

	/** Visual cable component (spawned at runtime) */
	UPROPERTY()
	TObjectPtr<UCableComponent> CableComponent;

	/** Perform the raycast and return the hit actor */
	AActor* TraceForGrapplePoint(FVector& OutHitLocation) const;

	/** Move the character toward the grapple point */
	void PullCharacterTowardTarget(float DeltaTime);

	/** Apply swing physics (pendulum motion around the grapple point) */
	void ApplySwingPhysics(float DeltaTime);

	/** Send a signal to the grapple target actor */
	void SendGrappleSignal(FName SignalName);

	/** Create the visual cable */
	void CreateCable();

	/** Destroy the visual cable */
	void DestroyCable();
};
