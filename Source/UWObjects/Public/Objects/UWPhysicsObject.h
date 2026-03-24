// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Interfaces/UWInteractable.h"
#include "UWPhysicsObject.generated.h"

class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWPhysicsImpactDelegate, AUWPhysicsObject*, PhysicsObject, AActor*, OtherActor, float, ForceMagnitude);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPhysicsGrabbedDelegate, AUWPhysicsObject*, PhysicsObject, AActor*, Grabber);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWPhysicsReleasedDelegate, AUWPhysicsObject*, PhysicsObject);

/**
 * UWPhysicsObject - Generic physics-enabled primitive.
 * Configurable mass, friction, bounciness. Supports grab interaction
 * and signal-driven force application. Sends collision impact signals
 * to connected primitives.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWPhysicsObject : public AUWPrimitive, public IUWInteractable
{
	GENERATED_BODY()

public:
	AUWPhysicsObject();

	// ========== Components ==========

	/** Physical mesh (root, simulates physics) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PhysicsMesh;

	// ========== Physics Settings ==========

	/** Mass in kg */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PhysicsObject|Settings", meta = (ClampMin = "0.01"))
	float Mass = 100.0f;

	/** Surface friction (0 = ice, 1 = rubber) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PhysicsObject|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Friction = 0.7f;

	/** Restitution / bounciness (0 = no bounce, 1 = perfect bounce) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PhysicsObject|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Bounciness = 0.3f;

	/** Whether physics simulation starts immediately on BeginPlay */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PhysicsObject|Settings")
	bool bStartSimulating = true;

	// ========== Grab Settings ==========

	/** Whether players can pick up this object */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PhysicsObject|Grab")
	bool bGrabbable = true;

	/** Maximum distance from which the object can be grabbed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PhysicsObject|Grab", meta = (ClampMin = "0.0", EditCondition = "bGrabbable"))
	float GrabDistance = 200.0f;

	/** Offset in front of the grabber where the object is held */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PhysicsObject|Grab", meta = (ClampMin = "0.0", EditCondition = "bGrabbable"))
	float GrabHoldDistance = 150.0f;

	/** Minimum impact force magnitude to trigger OnPhysicsImpact signal */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PhysicsObject|Settings", meta = (ClampMin = "0.0"))
	float ImpactThreshold = 100.0f;

	// ========== State ==========

	/** Whether the object is currently being held by an actor */
	UPROPERTY(BlueprintReadOnly, Category = "UW PhysicsObject|State", ReplicatedUsing = OnRep_IsGrabbed)
	bool bIsGrabbed = false;

	/** The actor currently holding this object */
	UPROPERTY(BlueprintReadOnly, Category = "UW PhysicsObject|State", Replicated)
	TWeakObjectPtr<AActor> GrabberActor;

	/** Is the object currently grabbed? */
	UFUNCTION(BlueprintPure, Category = "UW PhysicsObject|State")
	bool IsGrabbed() const { return bIsGrabbed; }

	/** Is physics simulation currently active? */
	UFUNCTION(BlueprintPure, Category = "UW PhysicsObject|State")
	bool IsSimulating() const;

	// ========== Functions ==========

	/** Attempt to grab the object. Returns true if successful. */
	UFUNCTION(BlueprintCallable, Category = "UW PhysicsObject|Control")
	bool TryGrab(AActor* Grabber);

	/** Release the grabbed object, re-enable physics */
	UFUNCTION(BlueprintCallable, Category = "UW PhysicsObject|Control")
	void ReleaseGrab();

	/** Enable physics simulation */
	UFUNCTION(BlueprintCallable, Category = "UW PhysicsObject|Control")
	void EnablePhysics();

	/** Disable physics simulation */
	UFUNCTION(BlueprintCallable, Category = "UW PhysicsObject|Control")
	void DisablePhysics();

	/** Apply an impulse to the object */
	UFUNCTION(BlueprintCallable, Category = "UW PhysicsObject|Control")
	void ApplyForce(FVector Direction, float ForceMagnitude);

	// ========== Events ==========

	/** Called on physics impact above threshold */
	UPROPERTY(BlueprintAssignable, Category = "UW PhysicsObject|Events")
	FUWPhysicsImpactDelegate OnPhysicsImpact;

	/** Called when grabbed */
	UPROPERTY(BlueprintAssignable, Category = "UW PhysicsObject|Events")
	FUWPhysicsGrabbedDelegate OnGrabbed;

	/** Called when released from grab */
	UPROPERTY(BlueprintAssignable, Category = "UW PhysicsObject|Events")
	FUWPhysicsReleasedDelegate OnGrabReleased;

	// ========== IUWInteractable ==========
	virtual bool CanInteract_Implementation(AActor* InInstigator) const override;
	virtual bool Interact_Implementation(AActor* InInstigator) override;
	virtual FText GetInteractionText_Implementation() const override;
	virtual int32 GetInteractionPriority_Implementation() const override { return 5; }

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event on impact */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW PhysicsObject|Events", meta = (DisplayName = "On Physics Impact"))
	void K2_OnPhysicsImpact(AActor* OtherActor, float ForceMagnitude);

	/** Blueprint event on grabbed */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW PhysicsObject|Events", meta = (DisplayName = "On Grabbed"))
	void K2_OnGrabbed(AActor* Grabber);

	/** Blueprint event on released */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW PhysicsObject|Events", meta = (DisplayName = "On Released"))
	void K2_OnReleased();

	UFUNCTION()
	void OnRep_IsGrabbed();

private:
	/** Original location for reset */
	FVector OriginalLocation = FVector::ZeroVector;

	/** Original rotation for reset */
	FRotator OriginalRotation = FRotator::ZeroRotator;

	/** Whether simulation was active before being grabbed */
	bool bWasSimulatingBeforeGrab = true;

	/** Called when the mesh hits something */
	UFUNCTION()
	void OnMeshHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		FVector NormalImpulse, const FHitResult& Hit);

	/** Apply configured physical material properties */
	void ApplyPhysicalProperties();

	/** Update grab follow position each tick */
	void UpdateGrabFollow(float DeltaTime);
};
