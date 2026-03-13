// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWCameraMode.generated.h"

UCLASS(Abstract, Blueprintable)
class UEWORLDSGAMEPLAY_API UUWCameraMode : public UObject
{
	GENERATED_BODY()
public:
	virtual void UpdateCamera(float DeltaTime, FVector& OutLocation, FRotator& OutRotation, float& OutFOV) PURE_VIRTUAL(UUWCameraMode::UpdateCamera, );

	UPROPERTY(EditDefaultsOnly, Category = "Camera") float BlendTime = 0.5f;
	UPROPERTY(EditDefaultsOnly, Category = "Camera") FGameplayTag CameraModeTag;

	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> TargetActor;
};
