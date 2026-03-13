// Copyright NALWorlds Team. All Rights Reserved.
#include "Camera/UWCameraMode_ThirdPerson.h"

void UUWCameraMode_ThirdPerson::UpdateCamera(float DeltaTime, FVector& OutLocation, FRotator& OutRotation, float& OutFOV)
{
	if (AActor* Target = TargetActor.Get())
	{
		FVector PivotLocation = Target->GetActorLocation() + TargetOffset;
		OutRotation = Target->GetActorRotation();
		OutLocation = PivotLocation - OutRotation.Vector() * ArmLength;

		if (bDoCollisionTest)
		{
			FHitResult Hit;
			FCollisionQueryParams Params;
			Params.AddIgnoredActor(Target);
			if (Target->GetWorld()->SweepSingleByChannel(Hit, PivotLocation, OutLocation,
				FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(12.0f), Params))
			{
				OutLocation = Hit.Location;
			}
		}
	}
}
