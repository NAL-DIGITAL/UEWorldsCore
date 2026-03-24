// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWBreakableJoint.generated.h"

class UPhysicsConstraintComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWJointBrokenDelegate, AUWBreakableJoint*, Joint);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWJointRepairedDelegate, AUWBreakableJoint*, Joint);

/**
 * UWBreakableJoint - Simple breakable connector between two actors.
 * Holds actors together with a physics constraint that breaks under force.
 * Supports auto-reset with configurable delay for repeating break/reform cycles.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWBreakableJoint : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWBreakableJoint();

	// ========== Components ==========

	/** The physics constraint holding actors together */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPhysicsConstraintComponent> JointConstraint;

	// ========== Joint Settings ==========

	/** First connected actor */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW BreakableJoint|Settings")
	TSoftObjectPtr<AActor> Actor1;

	/** Second connected actor */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW BreakableJoint|Settings")
	TSoftObjectPtr<AActor> Actor2;

	/** Linear force threshold to break the joint */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW BreakableJoint|Breaking", meta = (ClampMin = "0.0"))
	float BreakForce = 10000.0f;

	/** Angular torque threshold to break the joint */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW BreakableJoint|Breaking", meta = (ClampMin = "0.0"))
	float BreakTorque = 10000.0f;

	/** Whether the joint automatically reforms after breaking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW BreakableJoint|AutoReset")
	bool bAutoReset = false;

	/** Delay in seconds before auto-reset (only used if bAutoReset) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW BreakableJoint|AutoReset", meta = (ClampMin = "0.0", EditCondition = "bAutoReset"))
	float ResetDelay = 3.0f;

	// ========== State ==========

	/** Whether the joint is currently broken */
	UPROPERTY(BlueprintReadOnly, Category = "UW BreakableJoint|State", ReplicatedUsing = OnRep_IsBroken)
	bool bIsBroken = false;

	/** Number of times this joint has been broken */
	UPROPERTY(BlueprintReadOnly, Category = "UW BreakableJoint|State", Replicated)
	int32 BreakCount = 0;

	/** Is the joint currently broken? */
	UFUNCTION(BlueprintPure, Category = "UW BreakableJoint|State")
	bool IsBroken() const { return bIsBroken; }

	/** Get the number of times this joint has broken */
	UFUNCTION(BlueprintPure, Category = "UW BreakableJoint|State")
	int32 GetBreakCount() const { return BreakCount; }

	// ========== Functions ==========

	/** Force-break the joint */
	UFUNCTION(BlueprintCallable, Category = "UW BreakableJoint|Control")
	void BreakJoint();

	/** Repair the joint (reconnect actors) */
	UFUNCTION(BlueprintCallable, Category = "UW BreakableJoint|Control")
	void RepairJoint();

	// ========== Events ==========

	/** Called when the joint breaks */
	UPROPERTY(BlueprintAssignable, Category = "UW BreakableJoint|Events")
	FUWJointBrokenDelegate OnJointBroken;

	/** Called when the joint is repaired */
	UPROPERTY(BlueprintAssignable, Category = "UW BreakableJoint|Events")
	FUWJointRepairedDelegate OnJointRepaired;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event on joint broken */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW BreakableJoint|Events", meta = (DisplayName = "On Joint Broken"))
	void K2_OnJointBroken();

	/** Blueprint event on joint repaired */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW BreakableJoint|Events", meta = (DisplayName = "On Joint Repaired"))
	void K2_OnJointRepaired();

	UFUNCTION()
	void OnRep_IsBroken();

private:
	/** Configure and attach the constraint */
	void ConfigureJoint();

	/** Attach constraint to target actors */
	void AttachActors();

	/** Engine callback when the constraint breaks */
	UFUNCTION()
	void OnConstraintBrokenCallback(int32 ConstraintIndex);

	/** Timer callback for auto-reset */
	void OnAutoResetTimerFired();

	/** Handle for the auto-reset timer */
	FTimerHandle AutoResetTimerHandle;
};
