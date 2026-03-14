// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWLaunchPad.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWLaunchPadDelegate, AUWLaunchPad*, LaunchPad, AActor*, LaunchedActor);

/**
 * UWLaunchPad - Launches characters and physics bodies into the air on overlap.
 * Supports per-actor cooldowns, optional XY override, and signal broadcasting.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWLaunchPad : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWLaunchPad();

	// ========== Components ==========

	/** Visual mesh for the pad */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PadMesh;

	/** Trigger volume for detecting overlapping actors */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> TriggerBox;

	// ========== Configuration ==========

	/** Velocity to apply when launching */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|LaunchPad")
	FVector LaunchVelocity = FVector(0.0f, 0.0f, 2000.0f);

	/** If true, overrides horizontal velocity; if false, only adds vertical (Z) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|LaunchPad")
	bool bOverrideXY = false;

	/** Per-actor cooldown in seconds before same actor can be launched again */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|LaunchPad", meta = (ClampMin = "0.0"))
	float LaunchCooldown = 0.5f;

	/** If true, can trigger a launch animation on the character */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|LaunchPad")
	bool bPlayAnimation = true;

	// ========== Events ==========

	/** Fired when an actor is launched */
	UPROPERTY(BlueprintAssignable, Category = "UW Environment|LaunchPad|Events")
	FUWLaunchPadDelegate OnLaunched;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Blueprint event when an actor is launched */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Environment|LaunchPad|Events", meta = (DisplayName = "On Launched"))
	void K2_OnLaunched(AActor* LaunchedActor);

private:
	/** Per-actor last launch timestamp for cooldown tracking */
	TMap<TWeakObjectPtr<AActor>, float> LastLaunchTime;

	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/** Try to launch a specific actor; returns true if launched */
	bool TryLaunchActor(AActor* TargetActor);

	/** Clean up expired cooldown entries periodically */
	void CleanupCooldowns();
};
