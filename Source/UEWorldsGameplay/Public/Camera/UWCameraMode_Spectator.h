// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "Camera/UWCameraMode.h"
#include "UWCameraMode_Spectator.generated.h"

UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API UUWCameraMode_Spectator : public UUWCameraMode
{
	GENERATED_BODY()
public:
	UPROPERTY(EditDefaultsOnly, Category = "Spectator") float FlySpeed = 600.0f;
	virtual void UpdateCamera(float DeltaTime, FVector& OutLocation, FRotator& OutRotation, float& OutFOV) override;
};
