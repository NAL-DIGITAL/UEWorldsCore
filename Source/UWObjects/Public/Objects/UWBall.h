// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UWBall.generated.h"

class UStaticMeshComponent;
class USphereComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWBallPickedUpDelegate, APawn*, InPawn);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWBallDroppedDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWBallKickedDelegate, APawn*, InPawn, FVector, Direction);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWBallScoredDelegate, int32, TeamIndex);

/**
 * AUWBall - Physics-driven ball actor for sports game modes.
 * Supports carry, kick, throw, and tracks last-touched pawn.
 * Works in both soccer (kick-only) and basketball (carry) modes.
 */
UCLASS(BlueprintType)
class UWOBJECTS_API AUWBall : public AActor
{
	GENERATED_BODY()

public:
	AUWBall();

	// ========== Components ==========

	/** Physical ball mesh (root, simulates physics) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Ball")
	TObjectPtr<UStaticMeshComponent> BallMesh;

	/** Larger sphere for pickup/interaction detection */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Ball")
	TObjectPtr<USphereComponent> InteractionRange;

	// ========== Ball Settings ==========

	/** Radius of the ball's collision sphere */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Ball|Settings")
	float BallRadius = 25.0f;

	/** Mass in kg (default matches a soccer ball) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Ball|Settings")
	float BallMass = 0.45f;

	/** Force applied when kicking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Ball|Settings")
	float KickForce = 1500.0f;

	/** Force applied when throwing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Ball|Settings")
	float ThrowForce = 1000.0f;

	/** Maximum movement speed of a carrier while holding the ball */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Ball|Settings")
	float MaxCarrySpeed = 600.0f;

	/** Cooldown before ball can be picked up again after being dropped/kicked */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Ball|Settings")
	float PickupCooldown = 0.5f;

	/** If false, the ball cannot be carried — kick only (soccer style) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Ball|Settings")
	bool bCanBeCarried = true;

	// ========== Contact Kick (Rocket League-style) ==========

	/** When true, pawn body collision applies impulse based on pawn velocity */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Ball|Contact")
	bool bContactKick = false;

	/** Pawn velocity is multiplied by this to get ball impulse */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Ball|Contact", meta = (EditCondition = "bContactKick"))
	float ContactForceMultiplier = 3.0f;

	/** Minimum pawn speed (cm/s) to trigger a contact kick */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Ball|Contact", meta = (EditCondition = "bContactKick"))
	float MinContactSpeed = 200.0f;

	/** Maximum ball speed (cm/s) — clamps after any impulse */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Ball|Contact")
	float MaxBallSpeed = 6000.0f;

	/** Upward bias added to contact kick direction (0.0 = pure horizontal, 0.3 = slight lift) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Ball|Contact", meta = (EditCondition = "bContactKick", ClampMin = "0.0", ClampMax = "1.0"))
	float ContactLiftBias = 0.15f;

	// ========== Replicated State ==========

	/** Pawn currently carrying the ball (null if free) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW|Ball|State")
	TWeakObjectPtr<APawn> Carrier;

	/** Last pawn that touched/kicked the ball */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW|Ball|State")
	TWeakObjectPtr<APawn> LastTouchedBy;

	// ========== Functions ==========

	/** Attempt to pick up the ball. Returns true if successful. */
	UFUNCTION(BlueprintCallable, Category = "UW|Ball")
	bool TryPickup(APawn* InPawn);

	/** Drop the ball, re-enable physics */
	UFUNCTION(BlueprintCallable, Category = "UW|Ball")
	void Drop();

	/** Kick the ball with an impulse in the given direction */
	UFUNCTION(BlueprintCallable, Category = "UW|Ball")
	void Kick(FVector Direction, float Force);

	/** Throw the ball (release from carry + impulse) */
	UFUNCTION(BlueprintCallable, Category = "UW|Ball")
	void Throw(FVector Direction);

	/** Teleport ball to location and zero out velocity */
	UFUNCTION(BlueprintCallable, Category = "UW|Ball")
	void ResetToLocation(FVector Location);

	/** Is the ball currently being carried? */
	UFUNCTION(BlueprintPure, Category = "UW|Ball")
	bool IsCarried() const;

	/** Get the carrier pawn (null if not carried) */
	UFUNCTION(BlueprintPure, Category = "UW|Ball")
	APawn* GetCarrier() const;

	/** Get the last pawn that touched the ball */
	UFUNCTION(BlueprintPure, Category = "UW|Ball")
	APawn* GetLastTouchedBy() const;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|Ball|Events")
	FUWBallPickedUpDelegate OnBallPickedUp;

	UPROPERTY(BlueprintAssignable, Category = "UW|Ball|Events")
	FUWBallDroppedDelegate OnBallDropped;

	UPROPERTY(BlueprintAssignable, Category = "UW|Ball|Events")
	FUWBallKickedDelegate OnBallKicked;

	UPROPERTY(BlueprintAssignable, Category = "UW|Ball|Events")
	FUWBallScoredDelegate OnBallScored;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	/** Timer counting down before ball can be picked up again */
	float PickupCooldownTimer = 0.0f;

	/** Called when the ball mesh hits something */
	UFUNCTION()
	void OnBallHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		FVector NormalImpulse, const FHitResult& Hit);

	/** Attach ball to carrier */
	void AttachToCarrier(APawn* InPawn);

	/** Detach ball from carrier and re-enable physics */
	void DetachFromCarrier();
};
