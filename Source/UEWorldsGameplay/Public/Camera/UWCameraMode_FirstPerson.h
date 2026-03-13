// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "Camera/UWCameraMode.h"
#include "UWCameraMode_FirstPerson.generated.h"

UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API UUWCameraMode_FirstPerson : public UUWCameraMode
{
	GENERATED_BODY()
public:
	UPROPERTY(EditDefaultsOnly, Category = "FirstPerson") FName HeadSocketName = FName("head");
	virtual void UpdateCamera(float DeltaTime, FVector& OutLocation, FRotator& OutRotation, float& OutFOV) override;
};
