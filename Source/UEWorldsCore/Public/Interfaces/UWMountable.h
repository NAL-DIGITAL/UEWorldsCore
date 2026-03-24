// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "UObject/Interface.h"
#include "UWMountable.generated.h"

UINTERFACE(BlueprintType, MinimalAPI)
class UUWMountable : public UInterface { GENERATED_BODY() };

/**
 * IUWMountable — Interface for actors that can be mounted by a rider.
 *
 * Implemented by UWCompanionComponent (UWAI module) on companion actors.
 * Consumed by UWMountComponent (UWCharacter module) to perform mount/dismount
 * without direct cross-module header dependencies.
 */
class UEWORLDSCORE_API IUWMountable
{
	GENERATED_BODY()

public:
	/** Whether this actor can currently be mounted */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW Companion|Mount")
	bool CanBeMounted(ACharacter* Rider) const;
	virtual bool CanBeMounted_Implementation(ACharacter* Rider) const { return false; }

	/** Mount a rider onto this actor. Returns true on success. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW Companion|Mount")
	bool MountRider(ACharacter* Rider);
	virtual bool MountRider_Implementation(ACharacter* Rider) { return false; }

	/** Dismount the current rider. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW Companion|Mount")
	void DismountRider();
	virtual void DismountRider_Implementation() {}

	/** Get the movement speed of this mount */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW Companion|Mount")
	float GetMountMoveSpeed() const;
	virtual float GetMountMoveSpeed_Implementation() const { return 600.0f; }

	/** Get current mount stamina (0-1 normalized) */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW Companion|Mount")
	float GetMountStaminaPercent() const;
	virtual float GetMountStaminaPercent_Implementation() const { return 1.0f; }

	/** Whether the mount has stamina for sprinting */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW Companion|Mount")
	bool CanMountSprint() const;
	virtual bool CanMountSprint_Implementation() const { return true; }

	/** Notify the mount that sprint state changed (for stamina management) */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW Companion|Mount")
	void SetMountSprinting(bool bSprinting);
	virtual void SetMountSprinting_Implementation(bool bSprinting) {}
};
