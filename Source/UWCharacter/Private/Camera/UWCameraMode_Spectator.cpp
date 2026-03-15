// Copyright NALWorlds Team. All Rights Reserved.
#include "Camera/UWCameraMode_Spectator.h"

void UUWCameraMode_Spectator::UpdateCamera(float DeltaTime, FVector& OutLocation, FRotator& OutRotation, float& OutFOV)
{
	if (AActor* Target = TargetActor.Get())
	{
		// Follow mode: orbit around target
		OutLocation = Target->GetActorLocation() + FVector(0, 0, 200) - Target->GetActorForwardVector() * 500.0f;
		OutRotation = (Target->GetActorLocation() - OutLocation).Rotation();
	}
}
