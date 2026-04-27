// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "UWFallingPlatform.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

UENUM(BlueprintType)
enum class EUWFallingPlatformState : uint8
{
	/** Platform is stable and can be stood on */
	Stable UMETA(DisplayName = "Stable"),
	/** Platform is shaking, about to fall */
	Shaking UMETA(DisplayName = "Shaking"),
	/** Platform is falling downward */
	Falling UMETA(DisplayName = "Falling"),
	/** Platform is returning to its original position */
	Resetting UMETA(DisplayName = "Resetting")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWFallingPlatformTriggeredDelegate, AUWFallingPlatform*, Platform);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWFallingPlatformFellDelegate, AUWFallingPlatform*, Platform);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWFallingPlatformResetDelegate, AUWFallingPlatform*, Platform);

/**
 * UWFallingPlatform - Platform that falls after being stood on, then resets.
 * State machine: Stable → Shaking → Falling → Resetting → Stable
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWFallingPlatform : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWFallingPlatform();

	// ========== Components ==========

	/** Network optimization component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	/** Platform mesh with collision */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PlatformMesh;

	/** Trigger volume on top of platform to detect players stepping on */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> TriggerVolume;

	// ========== Settings ==========

	/** Delay after stepping on before the platform starts falling */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FallingPlatform|Settings", meta = (ClampMin = "0.0"))
	float FallDelay = 1.0f;

	/** Speed at which the platform falls (units per second) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FallingPlatform|Settings", meta = (ClampMin = "1.0"))
	float FallSpeed = 800.0f;

	/** Time to wait after falling before resetting */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FallingPlatform|Settings", meta = (ClampMin = "0.0"))
	float ResetDelay = 3.0f;

	/** Amplitude of the shaking effect during FallDelay */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FallingPlatform|Settings", meta = (ClampMin = "0.0"))
	float ShakeAmplitude = 2.0f;

	/** If true, platform resets back to original position after falling */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FallingPlatform|Settings")
	bool bResetAfterFall = true;

	/** Maximum distance the platform can fall before stopping */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FallingPlatform|Settings", meta = (ClampMin = "100.0"))
	float MaxFallDistance = 2000.0f;

	// ========== State ==========

	/** Current platform state */
	UPROPERTY(BlueprintReadOnly, Category = "UW FallingPlatform|State", ReplicatedUsing = OnRep_PlatformState)
	EUWFallingPlatformState PlatformState = EUWFallingPlatformState::Stable;

	/** Get current platform state */
	UFUNCTION(BlueprintPure, Category = "UW FallingPlatform|State")
	EUWFallingPlatformState GetPlatformState() const { return PlatformState; }

	// ========== Events ==========

	/** Called when the platform is triggered by a player stepping on it */
	UPROPERTY(BlueprintAssignable, Category = "UW FallingPlatform|Events")
	FUWFallingPlatformTriggeredDelegate OnPlatformTriggered;

	/** Called when the platform begins falling */
	UPROPERTY(BlueprintAssignable, Category = "UW FallingPlatform|Events")
	FUWFallingPlatformFellDelegate OnPlatformFell;

	/** Called when the platform finishes resetting to its original position */
	UPROPERTY(BlueprintAssignable, Category = "UW FallingPlatform|Events")
	FUWFallingPlatformResetDelegate OnPlatformReset;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW FallingPlatform|Events", meta = (DisplayName = "On Platform Triggered"))
	void K2_OnPlatformTriggered();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW FallingPlatform|Events", meta = (DisplayName = "On Platform Fell"))
	void K2_OnPlatformFell();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW FallingPlatform|Events", meta = (DisplayName = "On Platform Reset"))
	void K2_OnPlatformReset();

	UFUNCTION()
	void OnRep_PlatformState();

	UFUNCTION()
	void OnOverlapBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

private:
	/** Original location of the platform for reset */
	FVector OriginalLocation = FVector::ZeroVector;

	/** Original relative location of mesh for shake effect */
	FVector OriginalMeshRelativeLocation = FVector::ZeroVector;

	/** Timer tracking how long we've been in current state */
	float StateTimer = 0.0f;

	/** Distance fallen so far */
	float DistanceFallen = 0.0f;

	/** True when max fall distance reached and waiting for reset timer */
	bool bWaitingForReset = false;

	/** Timer handle for reset delay */
	FTimerHandle ResetDelayTimerHandle;

	/** Begin shake → fall sequence */
	void TriggerFall();

	/** Update shake effect during FallDelay */
	void UpdateShaking(float DeltaTime);

	/** Update falling movement */
	void UpdateFalling(float DeltaTime);

	/** Update reset interpolation back to original position */
	void UpdateResetting(float DeltaTime);

	/** Begin reset after delay */
	void BeginReset();

	/** Transition to a new state */
	void SetPlatformState(EUWFallingPlatformState NewState);

	/** Speed of the reset interpolation */
	static constexpr float ResetInterpSpeed = 5.0f;
};
