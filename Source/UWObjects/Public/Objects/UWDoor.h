// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "UWDoor.generated.h"

UENUM(BlueprintType)
enum class EUWDoorState : uint8
{
	Closed,
	Opening,
	Open,
	Closing
};

UENUM(BlueprintType)
enum class EUWDoorType : uint8
{
	/** Slide in one direction */
	Slide,
	/** Rotate around hinge */
	Swing,
	/** Two parts slide apart */
	Double,
	/** Custom animation */
	Animated
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWDoorStateChangedDelegate, AUWDoor*, Door, EUWDoorState, NewState);

/**
 * UWDoor - Interactive door primitive.
 * Supports various door types: sliding, swinging, double, animated.
 * Can be locked, require keys, or triggered by zones/events.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWDoor : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWDoor();

	// ========== Components ==========

	/** Network optimization component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	/** Root scene component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> DoorRoot;

	/** Door mesh (moves when opening/closing) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> DoorMesh;

	/** Frame mesh (static) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> FrameMesh;

	// ========== Door Settings ==========

	/** Type of door movement */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Door|Settings")
	EUWDoorType DoorType = EUWDoorType::Swing;

	/** Time to fully open/close */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Door|Settings", meta = (ClampMin = "0.1"))
	float OpenTime = 1.0f;

	/** If true, door closes automatically after OpenDuration */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Door|Settings")
	bool bAutoClose = true;

	/** Time door stays open before auto-closing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Door|Settings", meta = (EditCondition = "bAutoClose", ClampMin = "0.0"))
	float OpenDuration = 3.0f;

	/** If true, door opens when player approaches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Door|Settings")
	bool bOpenOnApproach = false;

	/** Approach distance for auto-open */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Door|Settings", meta = (EditCondition = "bOpenOnApproach", ClampMin = "50.0"))
	float ApproachDistance = 200.0f;

	// ========== Movement Settings ==========

	/** Slide distance (for Slide type) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Door|Movement", meta = (EditCondition = "DoorType == EUWDoorType::Slide || DoorType == EUWDoorType::Double"))
	FVector SlideOffset = FVector(0.0f, 0.0f, 200.0f);

	/** Swing angle in degrees (for Swing type) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Door|Movement", meta = (EditCondition = "DoorType == EUWDoorType::Swing", ClampMin = "0.0", ClampMax = "180.0"))
	float SwingAngle = 90.0f;

	/** If true, swings both directions based on player position */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Door|Movement", meta = (EditCondition = "DoorType == EUWDoorType::Swing"))
	bool bSwingBothWays = true;

	// ========== Lock Settings ==========

	/** If true, door is locked */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Door|Lock", meta = (ExposeOnSpawn = true))
	bool bLocked = false;

	/** Key item ID required to unlock (empty = no key needed) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Door|Lock")
	FName RequiredKeyID;

	/** If true, key is consumed when used */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Door|Lock", meta = (EditCondition = "!RequiredKeyID.IsNone()"))
	bool bConsumeKey = false;

	// ========== State ==========

	/** Current door state */
	UPROPERTY(BlueprintReadOnly, Category = "UW Door|State", ReplicatedUsing = OnRep_DoorState)
	EUWDoorState DoorState = EUWDoorState::Closed;

	/** Get current open percentage (0-1) */
	UFUNCTION(BlueprintPure, Category = "UW Door|State")
	float GetOpenPercent() const { return CurrentOpenPercent; }

	/** Is door fully open */
	UFUNCTION(BlueprintPure, Category = "UW Door|State")
	bool IsOpen() const { return DoorState == EUWDoorState::Open; }

	/** Is door fully closed */
	UFUNCTION(BlueprintPure, Category = "UW Door|State")
	bool IsClosed() const { return DoorState == EUWDoorState::Closed; }

	/** Is door currently moving */
	UFUNCTION(BlueprintPure, Category = "UW Door|State")
	bool IsMoving() const { return DoorState == EUWDoorState::Opening || DoorState == EUWDoorState::Closing; }

	// ========== Events ==========

	/** Called when door state changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Door|Events")
	FUWDoorStateChangedDelegate OnDoorStateChanged;

	// ========== Control ==========

	/** Open the door */
	UFUNCTION(BlueprintCallable, Category = "UW Door|Control")
	bool Open(AActor* Opener = nullptr);

	/** Close the door */
	UFUNCTION(BlueprintCallable, Category = "UW Door|Control")
	bool Close();

	/** Toggle door state */
	UFUNCTION(BlueprintCallable, Category = "UW Door|Control")
	bool Toggle(AActor* Opener = nullptr);

	/** Try to unlock with key */
	UFUNCTION(BlueprintCallable, Category = "UW Door|Control")
	bool TryUnlock(AActor* Opener, FName KeyID);

	/** Lock the door */
	UFUNCTION(BlueprintCallable, Category = "UW Door|Control")
	void Lock();

	/** Unlock the door (without key check) */
	UFUNCTION(BlueprintCallable, Category = "UW Door|Control")
	void Unlock();

	// ========== Signal System ==========

	/** Respond to incoming signals from connected primitives.
	 *  Default behavior: Toggle door on any signal, or use
	 *  bBoolValue (true=Open, false=Close) for explicit control. */
	virtual void ReceiveSignal(AUWPrimitive* Source, FName SignalName, const FUWSignalPayload& Payload) override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event for door opened */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Door|Events", meta = (DisplayName = "On Door Opened"))
	void K2_OnDoorOpened();

	/** Blueprint event for door closed */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Door|Events", meta = (DisplayName = "On Door Closed"))
	void K2_OnDoorClosed();

	/** Blueprint event for door locked */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Door|Events", meta = (DisplayName = "On Door Locked"))
	void K2_OnDoorLocked(AActor* Opener);

	/** Called when DoorState is replicated */
	UFUNCTION()
	void OnRep_DoorState();

private:
	/** Current open percentage */
	float CurrentOpenPercent = 0.0f;

	/** Target open percentage */
	float TargetOpenPercent = 0.0f;

	/** Initial door transform */
	FTransform InitialDoorTransform;

	/** Swing direction (-1 or 1) */
	float SwingDirection = 1.0f;

	/** Time when door fully opened (for auto-close) */
	float OpenedTime = 0.0f;

	/** Update door position based on open percent */
	void UpdateDoorPosition();

	/** Set door state and broadcast */
	void SetDoorState(EUWDoorState NewState);

	/** Check if instigator has required key */
	bool HasKey(AActor* Opener, FName KeyID) const;
};
