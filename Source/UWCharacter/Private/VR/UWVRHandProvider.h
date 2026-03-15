// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Interfaces/UWHandProvider.h"
#include "UWVRHandProvider.generated.h"

class UGripMotionControllerComponent;

/**
 * VR hand provider — reads transforms from VRExpansion's GripMotionControllerComponents.
 *
 * This class lives in UWCharacter's PRIVATE directory because it depends on VRExpansionPlugin,
 * which is a private dependency of the UWCharacter module.
 *
 * Attach to any AVRBaseCharacter (or its subclass). On BeginPlay it auto-discovers
 * the Left/Right GripMotionControllerComponents from the owning VRBaseCharacter.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent, DisplayName = "UW VR Hand Provider"))
class UUWVRHandProvider : public UActorComponent, public IUWHandProvider
{
	GENERATED_BODY()

public:
	UUWVRHandProvider();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ========== IUWHandProvider ==========
	virtual EUWHandMode GetHandMode() const override { return EUWHandMode::VR; }
	virtual FUWHandState GetHandState(EUWHand Hand) const override;
	virtual FVector GetPointerOrigin(EUWHand Hand) const override;
	virtual FVector GetPointerDirection(EUWHand Hand) const override;
	virtual bool IsGripPressed(EUWHand Hand) const override;
	virtual bool IsTriggerPressed(EUWHand Hand) const override;
	virtual bool IsHandTracking(EUWHand Hand) const override;

protected:
	/** Input action name for left trigger (bound in project input settings) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|VR Hand")
	FName LeftTriggerAction = TEXT("VR_LeftTrigger");

	/** Input action name for right trigger */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|VR Hand")
	FName RightTriggerAction = TEXT("VR_RightTrigger");

	/** Input action name for left grip */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|VR Hand")
	FName LeftGripAction = TEXT("VR_LeftGrip");

	/** Input action name for right grip */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|VR Hand")
	FName RightGripAction = TEXT("VR_RightGrip");

private:
	UPROPERTY()
	TObjectPtr<UGripMotionControllerComponent> LeftController;

	UPROPERTY()
	TObjectPtr<UGripMotionControllerComponent> RightController;

	FUWHandState LeftState;
	FUWHandState RightState;

	const FUWHandState& GetStateRef(EUWHand Hand) const;
	UGripMotionControllerComponent* GetController(EUWHand Hand) const;
	void UpdateHandState(EUWHand Hand);
};
