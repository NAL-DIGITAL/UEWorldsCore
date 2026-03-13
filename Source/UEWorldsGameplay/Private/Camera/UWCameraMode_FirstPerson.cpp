// Copyright NALWorlds Team. All Rights Reserved.
#include "Camera/UWCameraMode_FirstPerson.h"
#include "Components/SkeletalMeshComponent.h"

void UUWCameraMode_FirstPerson::UpdateCamera(float DeltaTime, FVector& OutLocation, FRotator& OutRotation, float& OutFOV)
{
	if (AActor* Target = TargetActor.Get())
	{
		if (USkeletalMeshComponent* Mesh = Target->FindComponentByClass<USkeletalMeshComponent>())
		{
			OutLocation = Mesh->GetSocketLocation(HeadSocketName);
			OutRotation = Target->GetActorRotation();
		}
		else
		{
			OutLocation = Target->GetActorLocation() + FVector(0, 0, 60);
			OutRotation = Target->GetActorRotation();
		}
	}
}
