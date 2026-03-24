// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Primitives/UWPrimitive.h"
#include "UWSecurityCamera.generated.h"

class UStaticMeshComponent;
class USpotLightComponent;
class USphereComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWCameraDetectionDelegate, AUWSecurityCamera*, Camera, AActor*, DetectedActor);

/**
 * AUWSecurityCamera - Sweeping security camera that detects players in a cone.
 * When a player is detected, sends a "PlayerDetected" signal to connected alarms.
 * Supports sweep rotation, disabling, and visual cone indicator via spotlight.
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWSecurityCamera : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWSecurityCamera();

	// ========== Components ==========

	/** Camera body mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> CameraMesh;

	/** Spot light showing the detection cone */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USpotLightComponent> DetectionConeLight;

	/** Detection sphere (broad phase) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> DetectionSphere;

	// ========== Settings ==========

	/** Half-angle of the detection cone (degrees) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW SecurityCamera|Settings", meta = (ClampMin = "5.0", ClampMax = "90.0"))
	float DetectionAngle = 45.0f;

	/** Maximum detection range */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW SecurityCamera|Settings", meta = (ClampMin = "100.0"))
	float DetectionRange = 2000.0f;

	/** Total sweep arc (degrees). 0 = no sweep (fixed camera). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW SecurityCamera|Settings", meta = (ClampMin = "0.0", ClampMax = "360.0"))
	float SweepAngle = 180.0f;

	/** Sweep speed (degrees per second) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW SecurityCamera|Settings", meta = (ClampMin = "1.0"))
	float SweepSpeed = 30.0f;

	/** Whether the camera can be disabled by receiving a signal */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW SecurityCamera|Settings")
	bool bCanBeDisabled = true;

	/** Whether to send an alert signal when a player is detected */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW SecurityCamera|Settings")
	bool bAlertOnDetect = true;

	/** Detection check interval (seconds). Lower = more responsive but more costly. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW SecurityCamera|Settings", meta = (ClampMin = "0.05"))
	float DetectionInterval = 0.2f;

	/** Optional gameplay tag attached to alert signals (e.g., for alarm routing) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW SecurityCamera|Settings")
	FGameplayTag AlertTag;

	// ========== State ==========

	/** Whether the camera is currently disabled */
	UPROPERTY(ReplicatedUsing = OnRep_bIsDisabledCamera, BlueprintReadOnly, Category = "UW SecurityCamera|State")
	bool bIsDisabledCamera = false;

	/** The last detected actor */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW SecurityCamera|State")
	TObjectPtr<AActor> DetectedActor;

	/** Is the camera currently detecting anyone? */
	UFUNCTION(BlueprintPure, Category = "UW SecurityCamera|State")
	bool IsDetecting() const { return IsValid(DetectedActor); }

	// ========== Functions ==========

	/** Disable the camera */
	UFUNCTION(BlueprintCallable, Category = "UW SecurityCamera")
	void DisableCamera();

	/** Enable the camera */
	UFUNCTION(BlueprintCallable, Category = "UW SecurityCamera")
	void EnableCamera();

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW SecurityCamera|Events")
	FUWCameraDetectionDelegate OnPlayerDetected;

	UPROPERTY(BlueprintAssignable, Category = "UW SecurityCamera|Events")
	FUWCameraDetectionDelegate OnPlayerLost;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW SecurityCamera|Events", meta = (DisplayName = "On Player Detected"))
	void K2_OnPlayerDetected(AActor* Actor);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW SecurityCamera|Events", meta = (DisplayName = "On Player Lost"))
	void K2_OnPlayerLost(AActor* Actor);

	UFUNCTION()
	void OnRep_bIsDisabledCamera();

private:
	/** Current sweep yaw offset from the base rotation */
	float CurrentSweepAngle = 0.0f;

	/** Sweep direction: +1 or -1 */
	float SweepDirection = 1.0f;

	/** Base rotation (set at BeginPlay) */
	FRotator BaseRotation;

	/** Time accumulator for detection interval */
	float DetectionTimer = 0.0f;

	/** Update the sweep rotation */
	void UpdateSweep(float DeltaTime);

	/** Perform detection check */
	void PerformDetection();

	/** Check if a specific actor is within the detection cone */
	bool IsActorInCone(AActor* Actor) const;

	/** Line-of-sight check to actor */
	bool HasLineOfSight(AActor* Actor) const;

	/** Send detection alert signal */
	void SendDetectionAlert(AActor* Actor);

	/** Send lost signal */
	void SendLostSignal(AActor* Actor);

	/** Update spotlight to match detection cone */
	void UpdateSpotlightCone();
};
