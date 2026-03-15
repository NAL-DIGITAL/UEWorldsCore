// Copyright NALWorlds Team. All Rights Reserved.
#include "Camera/UWCameraComponent.h"
#include "Camera/UWCameraMode.h"

UUWCameraComponent::UUWCameraComponent()
{
}

void UUWCameraComponent::SetCameraMode(TSubclassOf<UUWCameraMode> ModeClass)
{
	if (!ModeClass) return;

	ModeStack.Empty();
	UUWCameraMode* NewMode = NewObject<UUWCameraMode>(this, ModeClass);
	NewMode->TargetActor = GetOwner();
	ModeStack.Add(NewMode);

	BlendStartLocation = GetComponentLocation();
	BlendStartRotation = GetComponentRotation();
	BlendAlpha = 0.0f;
	ActiveMode = NewMode;
}

void UUWCameraComponent::PushCameraMode(TSubclassOf<UUWCameraMode> ModeClass)
{
	if (!ModeClass) return;

	UUWCameraMode* NewMode = NewObject<UUWCameraMode>(this, ModeClass);
	NewMode->TargetActor = GetOwner();
	ModeStack.Add(NewMode);

	BlendStartLocation = GetComponentLocation();
	BlendStartRotation = GetComponentRotation();
	BlendAlpha = 0.0f;
	ActiveMode = NewMode;
}

void UUWCameraComponent::PopCameraMode()
{
	if (ModeStack.Num() > 1)
	{
		ModeStack.Pop();
		ActiveMode = ModeStack.Last();
		BlendStartLocation = GetComponentLocation();
		BlendStartRotation = GetComponentRotation();
		BlendAlpha = 0.0f;
	}
}

UUWCameraMode* UUWCameraComponent::GetCurrentCameraMode() const
{
	return ActiveMode;
}

void UUWCameraComponent::GetCameraView(float DeltaTime, FMinimalViewInfo& DesiredView)
{
	Super::GetCameraView(DeltaTime, DesiredView);

	if (ActiveMode)
	{
		FVector DesiredLocation;
		FRotator DesiredRotation;
		float DesiredFOV = DesiredView.FOV;

		ActiveMode->UpdateCamera(DeltaTime, DesiredLocation, DesiredRotation, DesiredFOV);

		// Blend
		if (BlendAlpha < 1.0f && ActiveMode->BlendTime > 0.0f)
		{
			BlendAlpha = FMath::Clamp(BlendAlpha + DeltaTime / ActiveMode->BlendTime, 0.0f, 1.0f);
			DesiredLocation = FMath::Lerp(BlendStartLocation, DesiredLocation, BlendAlpha);
			DesiredRotation = FMath::Lerp(BlendStartRotation, DesiredRotation, BlendAlpha);
		}

		DesiredView.Location = DesiredLocation;
		DesiredView.Rotation = DesiredRotation;
		DesiredView.FOV = DesiredFOV;
	}
}
