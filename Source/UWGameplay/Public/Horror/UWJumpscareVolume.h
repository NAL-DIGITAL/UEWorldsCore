// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UWJumpscareVolume.generated.h"

class UBoxComponent;
class USceneComponent;
class USoundBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWScareTriggeredDelegate, APawn*, Target, float, Intensity);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWScareResetDelegate);

/**
 * Trigger volume that fires jumpscare events on overlap.
 * Supports one-shot and repeatable (cooldown-based) modes,
 * optional look-direction requirements, and applies sanity damage.
 */
UCLASS()
class UWGAMEPLAY_API AUWJumpscareVolume : public AActor
{
	GENERATED_BODY()

public:
	AUWJumpscareVolume();

	// ========== Components ==========

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Jumpscare")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Jumpscare")
	TObjectPtr<UBoxComponent> TriggerVolume;

	// ========== Properties ==========

	/** If true, this scare only triggers once */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Jumpscare")
	bool bOneShot = true;

	/** Whether this volume has already been triggered (replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_bHasTriggered, BlueprintReadOnly, Category = "UW|Jumpscare")
	bool bHasTriggered = false;

	/** Delay in seconds before the scare fires after overlap */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Jumpscare", meta = (ClampMin = "0.0"))
	float TriggerDelay = 0.0f;

	/** Cooldown between triggers for non-oneshot volumes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Jumpscare", meta = (ClampMin = "0.0", EditCondition = "!bOneShot"))
	float CooldownTime = 30.0f;

	/** Intensity of the scare effect (0-1 scale) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Jumpscare", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ScareIntensity = 1.0f;

	/** How much sanity to drain from the target */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Jumpscare", meta = (ClampMin = "0.0"))
	float SanityDamage = 15.0f;

	/** Sound to play when the scare triggers */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Jumpscare")
	TObjectPtr<USoundBase> ScareSound;

	/** If true, the pawn must be facing a specific direction to trigger */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Jumpscare")
	bool bRequiresLookDirection = false;

	/** Direction the player must be facing (world space) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Jumpscare", meta = (EditCondition = "bRequiresLookDirection"))
	FVector LookDirection = FVector::ForwardVector;

	/** Angle tolerance in degrees for the look direction check */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Jumpscare", meta = (ClampMin = "0.0", ClampMax = "180.0", EditCondition = "bRequiresLookDirection"))
	float LookAngleTolerance = 45.0f;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWScareTriggeredDelegate OnScareTriggered;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWScareResetDelegate OnScareReset;

	// ========== Functions ==========

	/** Manually trigger the scare on a target pawn */
	UFUNCTION(BlueprintCallable, Category = "UW|Jumpscare")
	void TriggerScare(APawn* Target);

	/** Reset the scare so it can be triggered again */
	UFUNCTION(BlueprintCallable, Category = "UW|Jumpscare")
	void ResetScare();

	/** Check whether this volume can currently trigger for the given pawn */
	UFUNCTION(BlueprintPure, Category = "UW|Jumpscare")
	bool CanTrigger(APawn* Target) const;

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	/** Timer handle for trigger delay */
	FTimerHandle TriggerDelayTimerHandle;

	/** Timer handle for cooldown */
	FTimerHandle CooldownTimerHandle;

	/** Whether cooldown is active (for non-oneshot volumes) */
	bool bIsOnCooldown = false;

	/** Overlap begin callback */
	UFUNCTION()
	void OnOverlapBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
		bool bFromSweep, const FHitResult& SweepResult);

	/** Check if the pawn is looking in the required direction */
	bool IsLookingInRequiredDirection(APawn* Target) const;

	/** Called after TriggerDelay has elapsed */
	void ExecuteDelayedScare(APawn* Target);

	/** Called when cooldown expires */
	void OnCooldownExpired();

	UFUNCTION()
	void OnRep_bHasTriggered();
};
