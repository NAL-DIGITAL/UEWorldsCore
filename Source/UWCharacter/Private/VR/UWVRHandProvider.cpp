// Copyright NALWorlds Team. All Rights Reserved.

#include "VR/UWVRHandProvider.h"
#include "GripMotionControllerComponent.h"
#include "VRBaseCharacter.h"
#include "MotionControllerComponent.h"

UUWVRHandProvider::UUWVRHandProvider()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	bAutoActivate = true;

	LeftState.Hand = EUWHand::Left;
	RightState.Hand = EUWHand::Right;
}

void UUWVRHandProvider::BeginPlay()
{
	Super::BeginPlay();

	// Auto-discover VRExpansion motion controllers from the owning VRBaseCharacter
	if (AVRBaseCharacter* VRChar = Cast<AVRBaseCharacter>(GetOwner()))
	{
		LeftController = VRChar->LeftMotionController;
		RightController = VRChar->RightMotionController;
	}
}

void UUWVRHandProvider::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UpdateHandState(EUWHand::Left);
	UpdateHandState(EUWHand::Right);
}

void UUWVRHandProvider::UpdateHandState(EUWHand Hand)
{
	FUWHandState& State = (Hand == EUWHand::Left) ? LeftState : RightState;
	const UGripMotionControllerComponent* Controller = GetController(Hand);

	if (!Controller)
	{
		State.bIsTracking = false;
		return;
	}

	// Transform from the motion controller component
	State.HandTransform = Controller->GetComponentTransform();
	State.bIsTracking = Controller->IsTracked();

	// Pointer ray: forward from the controller
	State.PointerOrigin = Controller->GetComponentLocation();
	State.PointerDirection = Controller->GetForwardVector();

	// Read trigger/grip from input actions
	// These will be bound via Enhanced Input or legacy input in the project settings
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (OwnerPawn && OwnerPawn->IsLocallyControlled())
	{
		const APlayerController* PC = Cast<APlayerController>(OwnerPawn->GetController());
		if (PC && PC->InputComponent)
		{
			const FName& TriggerAction = (Hand == EUWHand::Left) ? LeftTriggerAction : RightTriggerAction;
			const FName& GripAction = (Hand == EUWHand::Left) ? LeftGripAction : RightGripAction;

			State.TriggerAxis = PC->GetInputAnalogKeyState(FKey(TriggerAction));
			State.GripAxis = PC->GetInputAnalogKeyState(FKey(GripAction));
			State.bTriggerPressed = State.TriggerAxis > 0.5f;
			State.bGripPressed = State.GripAxis > 0.5f;
		}
	}
}

// ========== IUWHandProvider ==========

FUWHandState UUWVRHandProvider::GetHandState(EUWHand Hand) const
{
	return GetStateRef(Hand);
}

FVector UUWVRHandProvider::GetPointerOrigin(EUWHand Hand) const
{
	return GetStateRef(Hand).PointerOrigin;
}

FVector UUWVRHandProvider::GetPointerDirection(EUWHand Hand) const
{
	return GetStateRef(Hand).PointerDirection;
}

bool UUWVRHandProvider::IsGripPressed(EUWHand Hand) const
{
	return GetStateRef(Hand).bGripPressed;
}

bool UUWVRHandProvider::IsTriggerPressed(EUWHand Hand) const
{
	return GetStateRef(Hand).bTriggerPressed;
}

bool UUWVRHandProvider::IsHandTracking(EUWHand Hand) const
{
	return GetStateRef(Hand).bIsTracking;
}

const FUWHandState& UUWVRHandProvider::GetStateRef(EUWHand Hand) const
{
	return (Hand == EUWHand::Left) ? LeftState : RightState;
}

UGripMotionControllerComponent* UUWVRHandProvider::GetController(EUWHand Hand) const
{
	return (Hand == EUWHand::Left) ? LeftController.Get() : RightController.Get();
}
