// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWGrapplePoint.generated.h"

class UStaticMeshComponent;
class USphereComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWGrapplePointDelegate, AUWGrapplePoint*, GrapplePoint, AActor*, User);

/**
 * AUWGrapplePoint - A point that characters can grapple to.
 * Works with UUWGrappleHookComponent on the character side.
 * Tagged with UW.Traversal.GrapplePoint for detection.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWGrapplePoint : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWGrapplePoint();

	// ========== Components ==========

	/** Visual mesh (hook point indicator) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PointMesh;

	/** Detection sphere for grapple range display */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> DetectionSphere;

	// ========== Settings ==========

	/** Whether this grapple point is currently usable */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW GrapplePoint|Settings", ReplicatedUsing = OnRep_bIsAvailable)
	bool bIsAvailable = true;

	/** If true, can only be used once before becoming unavailable */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW GrapplePoint|Settings")
	bool bSingleUse = false;

	/** Cooldown between uses (0 = no cooldown) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW GrapplePoint|Settings", meta = (ClampMin = "0.0"))
	float Cooldown = 0.0f;

	/** If true, the character is pulled to the exact point location. Otherwise, pulled to the hit location. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW GrapplePoint|Settings")
	bool bPullPlayerToExactPoint = true;

	/** Detection radius (for UI indicator display) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW GrapplePoint|Settings", meta = (ClampMin = "100.0"))
	float DetectionRadius = 3000.0f;

	// ========== State ==========

	/** Whether this point is currently in use */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW GrapplePoint|State")
	bool bInUse = false;

	/** The actor currently grappling to this point */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW GrapplePoint|State")
	TObjectPtr<AActor> CurrentUser;

	/** Can this grapple point be used right now? */
	UFUNCTION(BlueprintPure, Category = "UW GrapplePoint|State")
	bool CanBeGrappled() const;

	// ========== Functions ==========

	/** Called when a grapple attaches to this point */
	UFUNCTION(BlueprintCallable, Category = "UW GrapplePoint")
	void OnGrappleAttach(AActor* User);

	/** Called when a grapple detaches from this point */
	UFUNCTION(BlueprintCallable, Category = "UW GrapplePoint")
	void OnGrappleDetach(AActor* User);

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW GrapplePoint|Events")
	FUWGrapplePointDelegate OnGrappleAttached;

	UPROPERTY(BlueprintAssignable, Category = "UW GrapplePoint|Events")
	FUWGrapplePointDelegate OnGrappleDetached;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW GrapplePoint|Events", meta = (DisplayName = "On Grapple Attached"))
	void K2_OnGrappleAttached(AActor* User);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW GrapplePoint|Events", meta = (DisplayName = "On Grapple Detached"))
	void K2_OnGrappleDetached(AActor* User);

	UFUNCTION()
	void OnRep_bIsAvailable();

private:
	/** Last use timestamp for cooldown */
	float LastUseTime = -100.0f;

	/** Check cooldown status */
	bool IsOnCooldown() const;

	/** Start cooldown timer */
	void StartCooldown();

	/** Timer handle for cooldown reset */
	FTimerHandle CooldownTimerHandle;

	/** Reset availability after cooldown */
	void OnCooldownExpired();
};
