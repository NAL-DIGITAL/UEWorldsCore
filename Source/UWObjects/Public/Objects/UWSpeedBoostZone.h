// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWZone.h"
#include "UWSpeedBoostZone.generated.h"

class UGameplayEffect;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSpeedBoostDelegate, AUWSpeedBoostZone*, Zone, AActor*, BoostedActor);

/**
 * UWSpeedBoostZone - Velocity multiplier area for racing.
 * Multiplies movement speed while inside and for a duration after leaving.
 * Can affect characters, vehicles, or both.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWSpeedBoostZone : public AUWZone
{
	GENERATED_BODY()

public:
	AUWSpeedBoostZone();

	// ========== Settings ==========

	/** Speed multiplier applied while in zone */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SpeedBoostZone|Settings", meta = (ClampMin = "0.1", ClampMax = "10.0"))
	float SpeedMultiplier = 2.0f;

	/** Duration of boost after leaving the zone (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SpeedBoostZone|Settings", meta = (ClampMin = "0.0"))
	float BoostDuration = 3.0f;

	/** Whether to affect vehicle pawns */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SpeedBoostZone|Settings")
	bool bAffectsVehicles = true;

	/** Whether to affect characters */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SpeedBoostZone|Settings")
	bool bAffectsCharacters = true;

	/** Optional override direction for the boost (zero = use actor direction) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SpeedBoostZone|Settings")
	FVector BoostDirection = FVector::ZeroVector;

	// ========== Events ==========

	/** Called when an actor receives the speed boost */
	UPROPERTY(BlueprintAssignable, Category = "UW SpeedBoostZone|Events")
	FUWSpeedBoostDelegate OnActorBoosted;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW SpeedBoostZone|Events", meta = (DisplayName = "On Actor Boosted"))
	void K2_OnActorBoosted(AActor* BoostedActor);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW SpeedBoostZone|Events", meta = (DisplayName = "On Boost Expired"))
	void K2_OnBoostExpired(AActor* Actor);

private:
	/** Track boosted actors and their original walk speed */
	struct FBoostedActorInfo
	{
		TWeakObjectPtr<AActor> Actor;
		float OriginalMaxWalkSpeed = 0.0f;
		FTimerHandle ExpiryTimer;
		bool bInsideZone = true;
	};

	TMap<TWeakObjectPtr<AActor>, FBoostedActorInfo> BoostedActors;

	UFUNCTION()
	void HandleActorEntered(AUWZone* Zone, AActor* Actor);

	UFUNCTION()
	void HandleActorExited(AUWZone* Zone, AActor* Actor);

	/** Apply boost to an actor */
	void ApplyBoost(AActor* Actor);

	/** Remove boost from an actor */
	void RemoveBoost(AActor* Actor);

	/** Called when boost timer expires after leaving zone */
	void OnBoostExpired(TWeakObjectPtr<AActor> WeakActor);

	/** Check if actor is eligible for boost */
	bool IsEligible(AActor* Actor) const;

	/** Remove all active boosts */
	void RemoveAllBoosts();
};
