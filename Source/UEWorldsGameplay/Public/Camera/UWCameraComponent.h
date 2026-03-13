// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "UWCameraComponent.generated.h"

class UUWCameraMode;

UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UEWORLDSGAMEPLAY_API UUWCameraComponent : public UCameraComponent
{
	GENERATED_BODY()
public:
	UUWCameraComponent();

	UFUNCTION(BlueprintCallable, Category = "UW|Camera")
	void SetCameraMode(TSubclassOf<UUWCameraMode> ModeClass);

	UFUNCTION(BlueprintCallable, Category = "UW|Camera")
	void PushCameraMode(TSubclassOf<UUWCameraMode> ModeClass);

	UFUNCTION(BlueprintCallable, Category = "UW|Camera")
	void PopCameraMode();

	UFUNCTION(BlueprintPure, Category = "UW|Camera")
	UUWCameraMode* GetCurrentCameraMode() const;

	virtual void GetCameraView(float DeltaTime, FMinimalViewInfo& DesiredView) override;

protected:
	UPROPERTY()
	TArray<TObjectPtr<UUWCameraMode>> ModeStack;

	UPROPERTY()
	TObjectPtr<UUWCameraMode> ActiveMode;

	float BlendAlpha = 0.0f;
	FVector BlendStartLocation;
	FRotator BlendStartRotation;
};
