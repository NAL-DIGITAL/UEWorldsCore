// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWBoostPickup.generated.h"

class USphereComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWBoostPickupCollectedDelegate, AUWBoostPickup*, Pad, APawn*, Collector);

/**
 * AUWBoostPickup — Rocket League-style boost fuel pickup.
 *
 * When a character with UUWBoostComponent overlaps, boost fuel is added.
 * The pickup deactivates and respawns after a configurable delay.
 * Small pickups give partial boost; large pickups fill to 100%.
 *
 * Not to be confused with UWBoostPad (UWGameplay/Vehicle) which applies
 * directional velocity impulse. This actor manages boost FUEL, not velocity.
 */
UCLASS(BlueprintType)
class UWOBJECTS_API AUWBoostPickup : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWBoostPickup();

	// ========== Components ==========

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|BoostPickup")
	TObjectPtr<USphereComponent> CollectionRange;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|BoostPickup")
	TObjectPtr<UStaticMeshComponent> PickupMesh;

	// ========== Settings ==========

	/** Amount of boost fuel to add (ignored if bFullBoost is true) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BoostPickup|Settings")
	float BoostAmount = 12.0f;

	/** If true, fills boost to 100% regardless of BoostAmount */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BoostPickup|Settings")
	bool bFullBoost = false;

	/** Time in seconds before the pickup respawns after being collected */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BoostPickup|Settings")
	float RespawnTime = 4.0f;

	/** If true, only characters with less than max boost can collect */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BoostPickup|Settings")
	bool bRequireNotFull = true;

	// ========== State ==========

	/** Is the pickup currently available for collection? */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW|BoostPickup|State")
	bool bIsAvailable = true;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|BoostPickup|Events")
	FUWBoostPickupCollectedDelegate OnBoostCollected;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnPickupOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep,
		const FHitResult& SweepResult);

	void Collect(APawn* Collector);
	void Respawn();

	FTimerHandle RespawnTimer;
};
