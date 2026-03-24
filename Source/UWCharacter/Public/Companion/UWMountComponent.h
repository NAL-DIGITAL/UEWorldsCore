// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWMountComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWMountedDelegate, AActor*, Mount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWDismountedDelegate, AActor*, Mount);

/**
 * UWMountComponent — Attached to the player/rider character.
 *
 * Handles mount/dismount interaction, driving the mount's movement via
 * player input, and managing camera and movement mode transitions.
 *
 * The companion actor must implement IUWMountable (from UEWorldsCore).
 * UWCompanionComponent (UWAI module) implements this interface. This avoids
 * a direct dependency from UWCharacter → UWAI.
 *
 * Place this component on AUWCharacter (or any character that should be able
 * to ride companions). It does NOT need to be on every character — only on
 * characters that the player controls and wants to mount.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWCHARACTER_API UUWMountComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWMountComponent();

	// ===== State =====

	/** Currently mounted companion actor (null if not mounted) */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentMount, BlueprintReadOnly, Category = "UW Companion|Mount")
	TWeakObjectPtr<AActor> CurrentMount;

	/** Whether the rider is currently mounted */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW Companion|Mount")
	bool bIsMounted = false;

	/** Maximum distance from which the rider can mount a companion */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Mount", meta = (ClampMin = "100.0"))
	float MountInteractionDistance = 300.0f;

	/** Whether the mount is currently sprinting (affects stamina drain) */
	UPROPERTY(BlueprintReadWrite, Category = "UW Companion|Mount")
	bool bIsSprinting = false;

	// ===== Actions =====

	/**
	 * Attempt to mount an actor that implements IUWMountable.
	 * Checks distance, calls IUWMountable::CanBeMounted/MountRider,
	 * attaches the rider, and switches movement modes.
	 * @return true if mounting succeeded
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Mount")
	bool TryMount(AActor* MountActor);

	/**
	 * Dismount from the current mount.
	 * Calls IUWMountable::DismountRider, detaches the rider,
	 * restores movement mode, and places the rider beside the mount.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Mount")
	void Dismount();

	/** Is this character currently mounted? */
	UFUNCTION(BlueprintPure, Category = "UW Companion|Mount")
	bool IsMounted() const { return bIsMounted && CurrentMount.IsValid(); }

	/** Get the current mount actor (null if not mounted) */
	UFUNCTION(BlueprintPure, Category = "UW Companion|Mount")
	AActor* GetMount() const { return CurrentMount.Get(); }

	/**
	 * Drive mount movement from player input.
	 * Call this from the character's Input_Move handler when mounted.
	 * Queries IUWMountable for speed and stamina.
	 * @param WorldDirection - Desired movement direction in world space
	 * @param bSprint - Whether sprint is held
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Mount")
	void DriveMountMovement(const FVector& WorldDirection, bool bSprint = false);

	// ===== Delegates =====

	UPROPERTY(BlueprintAssignable, Category = "UW Companion|Mount|Events")
	FUWMountedDelegate OnMounted;

	UPROPERTY(BlueprintAssignable, Category = "UW Companion|Mount|Events")
	FUWDismountedDelegate OnDismounted;

	/**
	 * Find the nearest mountable actor (implementing IUWMountable) within range.
	 * Returns null if none found.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Mount")
	AActor* FindNearestMountable() const;

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION()
	void OnRep_CurrentMount();

private:
	/** Get the rider character (owner of this component) */
	ACharacter* GetRiderCharacter() const;
};
