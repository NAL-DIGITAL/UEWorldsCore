// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWPhysicsConstraint.generated.h"

class UPhysicsConstraintComponent;

/**
 * Constraint type for UWPhysicsConstraint.
 */
UENUM(BlueprintType)
enum class EUWConstraintType : uint8
{
	/** No relative movement allowed */
	Fixed,
	/** Rotation around one axis (like a door hinge) */
	Hinge,
	/** Linear movement along one axis (like a piston) */
	Prismatic,
	/** Rotation around all axes, no linear (like a shoulder joint) */
	BallSocket,
	/** All movement free (spring connection) */
	Free
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWConstraintBrokenDelegate, AUWPhysicsConstraint*, Constraint);

/**
 * UWPhysicsConstraint - Physics constraint wrapper as a primitive.
 * Connects two actors with a configurable physics constraint.
 * Supports fixed, hinge, prismatic, ball-socket, and free constraint types.
 * Can break under force and supports spring behavior.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWPhysicsConstraint : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWPhysicsConstraint();

	// ========== Components ==========

	/** The physics constraint component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPhysicsConstraintComponent> ConstraintComponent;

	// ========== Constraint Settings ==========

	/** Type of constraint to create */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PhysicsConstraint|Settings")
	EUWConstraintType ConstraintType = EUWConstraintType::Fixed;

	/** First constrained actor */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PhysicsConstraint|Settings")
	TSoftObjectPtr<AActor> ConstrainedActor1;

	/** Second constrained actor */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PhysicsConstraint|Settings")
	TSoftObjectPtr<AActor> ConstrainedActor2;

	/** Force required to break the constraint (0 = unbreakable) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PhysicsConstraint|Breaking", meta = (ClampMin = "0.0"))
	float BreakForce = 0.0f;

	/** Whether to auto-attach to overlapping physics actors on BeginPlay */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PhysicsConstraint|Settings")
	bool bAutoAttach = false;

	/** Angular limit in degrees (for Hinge type) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PhysicsConstraint|Limits", meta = (ClampMin = "0.0", ClampMax = "180.0", EditCondition = "ConstraintType == EUWConstraintType::Hinge"))
	float AngularLimit = 90.0f;

	/** Linear limit in cm (for Prismatic type) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PhysicsConstraint|Limits", meta = (ClampMin = "0.0", EditCondition = "ConstraintType == EUWConstraintType::Prismatic"))
	float LinearLimit = 100.0f;

	/** Spring stiffness (0 = rigid, higher = stiffer spring) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PhysicsConstraint|Spring", meta = (ClampMin = "0.0"))
	float Stiffness = 0.0f;

	/** Spring damping (reduces oscillation) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PhysicsConstraint|Spring", meta = (ClampMin = "0.0"))
	float Damping = 0.0f;

	// ========== State ==========

	/** Whether the constraint has been broken */
	UPROPERTY(BlueprintReadOnly, Category = "UW PhysicsConstraint|State", ReplicatedUsing = OnRep_IsBroken)
	bool bIsBroken = false;

	/** Whether the constraint motor is locked (preventing movement) */
	UPROPERTY(BlueprintReadOnly, Category = "UW PhysicsConstraint|State", Replicated)
	bool bIsLocked = false;

	/** Is the constraint currently broken? */
	UFUNCTION(BlueprintPure, Category = "UW PhysicsConstraint|State")
	bool IsBroken() const { return bIsBroken; }

	/** Is the constraint motor currently locked? */
	UFUNCTION(BlueprintPure, Category = "UW PhysicsConstraint|State")
	bool IsLocked() const { return bIsLocked; }

	// ========== Functions ==========

	/** Break the constraint */
	UFUNCTION(BlueprintCallable, Category = "UW PhysicsConstraint|Control")
	void BreakConstraint();

	/** Rebuild the constraint (reconnect actors) */
	UFUNCTION(BlueprintCallable, Category = "UW PhysicsConstraint|Control")
	void RebuildConstraint();

	/** Lock the constraint motor (prevent movement) */
	UFUNCTION(BlueprintCallable, Category = "UW PhysicsConstraint|Control")
	void LockConstraint();

	/** Unlock the constraint motor (allow movement) */
	UFUNCTION(BlueprintCallable, Category = "UW PhysicsConstraint|Control")
	void UnlockConstraint();

	// ========== Events ==========

	/** Called when the constraint breaks */
	UPROPERTY(BlueprintAssignable, Category = "UW PhysicsConstraint|Events")
	FUWConstraintBrokenDelegate OnConstraintBroken;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event on constraint broken */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW PhysicsConstraint|Events", meta = (DisplayName = "On Constraint Broken"))
	void K2_OnConstraintBroken();

	/** Blueprint event on constraint rebuilt */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW PhysicsConstraint|Events", meta = (DisplayName = "On Constraint Rebuilt"))
	void K2_OnConstraintRebuilt();

	UFUNCTION()
	void OnRep_IsBroken();

private:
	/** Configure the constraint component based on ConstraintType */
	void ConfigureConstraint();

	/** Attach constraint to the two target actors */
	void AttachActors();

	/** Find and attach to overlapping physics actors */
	void AutoAttachToOverlapping();

	/** Called by the engine when constraint breaks */
	UFUNCTION()
	void OnConstraintBrokenCallback(int32 ConstraintIndex);
};
