// Copyright NALWorlds Team. All Rights Reserved.

#include "Components/UWDesktopHandProvider.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

UUWDesktopHandProvider::UUWDesktopHandProvider()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	bAutoActivate = true;

	CachedState.Hand = EUWHand::Right;
}

void UUWDesktopHandProvider::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UpdateFromMouse();
}

void UUWDesktopHandProvider::UpdateFromMouse()
{
	CachedState.bIsTracking = false;

	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!OwnerPawn)
	{
		return;
	}

	const APlayerController* PC = Cast<APlayerController>(OwnerPawn->GetController());
	if (!PC)
	{
		return;
	}

	FVector WorldOrigin, WorldDirection;
	if (!PC->DeprojectMousePositionToWorld(WorldOrigin, WorldDirection))
	{
		return;
	}

	CachedState.bIsTracking = true;
	CachedState.PointerOrigin = WorldOrigin;
	CachedState.PointerDirection = WorldDirection;

	// Virtual hand sits along the ray at VirtualHandDistance from the camera
	const FVector HandLocation = WorldOrigin + WorldDirection * VirtualHandDistance;
	const FRotator HandRotation = WorldDirection.Rotation();
	CachedState.HandTransform = FTransform(HandRotation, HandLocation);

	// Mouse buttons → trigger/grip
	CachedState.bTriggerPressed = PC->IsInputKeyDown(EKeys::LeftMouseButton);
	CachedState.bGripPressed = PC->IsInputKeyDown(EKeys::RightMouseButton);
	CachedState.TriggerAxis = CachedState.bTriggerPressed ? 1.0f : 0.0f;
	CachedState.GripAxis = CachedState.bGripPressed ? 1.0f : 0.0f;
}

// ========== IUWHandProvider ==========

FUWHandState UUWDesktopHandProvider::GetHandState(EUWHand Hand) const
{
	// Desktop only has one pointer — always return the same state regardless of hand
	return CachedState;
}

FVector UUWDesktopHandProvider::GetPointerOrigin(EUWHand Hand) const
{
	return CachedState.PointerOrigin;
}

FVector UUWDesktopHandProvider::GetPointerDirection(EUWHand Hand) const
{
	return CachedState.PointerDirection;
}

bool UUWDesktopHandProvider::IsGripPressed(EUWHand Hand) const
{
	return CachedState.bGripPressed;
}

bool UUWDesktopHandProvider::IsTriggerPressed(EUWHand Hand) const
{
	return CachedState.bTriggerPressed;
}

bool UUWDesktopHandProvider::IsHandTracking(EUWHand Hand) const
{
	return CachedState.bIsTracking;
}
