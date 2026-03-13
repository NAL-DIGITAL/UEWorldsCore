// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "Camera/UWCameraMode.h"
#include "UWCameraMode_ThirdPerson.generated.h"

UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API UUWCameraMode_ThirdPerson : public UUWCameraMode
{
	GENERATED_BODY()
public:
	UPROPERTY(EditDefaultsOnly, Category = "ThirdPerson") float ArmLength = 300.0f;
	UPROPERTY(EditDefaultsOnly, Category = "ThirdPerson") FVector TargetOffset = FVector(0.0f, 0.0f, 60.0f);
	UPROPERTY(EditDefaultsOnly, Category = "ThirdPerson") bool bDoCollisionTest = true;

	virtual void UpdateCamera(float DeltaTime, FVector& OutLocation, FRotator& OutRotation, float& OutFOV) override;
};
