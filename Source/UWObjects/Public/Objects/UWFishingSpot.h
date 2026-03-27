// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWFishingSpot.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UUWFishDatabase;
struct FUWFishEntry;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWFishingSpotCatchDelegate, AUWFishingSpot*, Spot, AActor*, Fisher, FName, FishID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWFishingSpotDepletedDelegate, AUWFishingSpot*, Spot);

/**
 * UWFishingSpot - Zone where fishing is possible.
 *
 * Place in or near water to define a fishable area. Defines what fish are available
 * via the assigned UUWFishDatabase, and controls spawn conditions (bite chance, wait
 * times, stock limits, simultaneous fisher cap).
 *
 * Integrates with the Signal System:
 *  - Receives "Restock" to refill depleted fish stock.
 *  - Sends "FishCaught" when someone catches a fish (with FishID in CustomStrings).
 *  - Sends "SpotDepleted" when stock runs out (if not infinite).
 *
 * Designed to pair with UWFishingComponent on the player character.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWFishingSpot : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWFishingSpot();

	// ========== Components ==========

	/** Visual marker mesh (buoy, sign, etc.) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> SpotMesh;

	/** Sphere defining the fishable radius (overlap check for cast range) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> CastVolume;

	// ========== Settings ==========

	/** Database of fish available at this spot */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Fishing|Settings")
	TObjectPtr<UUWFishDatabase> FishDatabase;

	/** Maximum distance from spot center a player can cast from */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Fishing|Settings", meta = (ClampMin = "50.0"))
	float CastRadius = 500.0f;

	/** Base probability of a bite per second while waiting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Settings", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float BiteChancePerSecond = 0.15f;

	/** Minimum seconds before a bite can occur after casting */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Fishing|Settings", meta = (ClampMin = "0.0"))
	float MinWaitTime = 3.0f;

	/** Maximum seconds before a bite is guaranteed (if no earlier random bite) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Fishing|Settings", meta = (ClampMin = "1.0"))
	float MaxWaitTime = 15.0f;

	/** Maximum number of players fishing at this spot simultaneously */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Fishing|Settings", meta = (ClampMin = "1"))
	int32 MaxSimultaneousFishers = 4;

	// ========== Stock ==========

	/** If true, fish supply is unlimited (stock map is ignored) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Stock")
	bool bInfiniteStock = true;

	/** Per-fish stock remaining (FishID -> count). Only used if bInfiniteStock is false. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Stock", meta = (EditCondition = "!bInfiniteStock"))
	TMap<FName, int32> FishStock;

	// ========== Bait / Environment (forwarded to UWFishDatabase) ==========

	/** Current bait type active at this spot (set via signal or externally) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Environment")
	FName CurrentBait = NAME_None;

	/** Current time of day at this spot */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Environment")
	FName CurrentTimeOfDay = NAME_None;

	/** Current weather at this spot */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Environment")
	FName CurrentWeather = NAME_None;

	// ========== Queries ==========

	/** Is a player allowed to start fishing at this spot? */
	UFUNCTION(BlueprintPure, Category = "UW Fishing|State")
	bool CanStartFishing(AActor* Fisher) const;

	/** Get number of active fishers */
	UFUNCTION(BlueprintPure, Category = "UW Fishing|State")
	int32 GetActiveFisherCount() const { return ActiveFishers.Num(); }

	/** Check if this spot has any stock remaining (always true if infinite) */
	UFUNCTION(BlueprintPure, Category = "UW Fishing|State")
	bool HasStock() const;

	/** Get remaining stock for a specific fish type (-1 if infinite) */
	UFUNCTION(BlueprintPure, Category = "UW Fishing|State")
	int32 GetStockForFish(FName FishID) const;

	// ========== Fisher Registration (called by UWFishingComponent) ==========

	/** Register an active fisher. Returns false if spot is full. */
	bool RegisterFisher(AActor* Fisher);

	/** Unregister a fisher when they stop fishing */
	void UnregisterFisher(AActor* Fisher);

	/**
	 * Pick a random fish from the database using the current conditions.
	 * Decrements stock if not infinite.
	 * @param RNG Random stream to use.
	 * @param OutFish The selected fish entry.
	 * @return true if a fish was selected.
	 */
	bool SelectFish(FRandomStream& RNG, FUWFishEntry& OutFish);

	/** Notify the spot that a fish was caught (for signals, events, stock) */
	void NotifyFishCaught(AActor* Fisher, const FUWFishEntry& CaughtFish);

	// ========== Events ==========

	/** Fired when any fisher catches a fish at this spot */
	UPROPERTY(BlueprintAssignable, Category = "UW Fishing|Events")
	FUWFishingSpotCatchDelegate OnFishCaught;

	/** Fired when the stock is depleted (only if not infinite) */
	UPROPERTY(BlueprintAssignable, Category = "UW Fishing|Events")
	FUWFishingSpotDepletedDelegate OnSpotDepleted;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Blueprint event when a fish is caught */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Fishing|Events", meta = (DisplayName = "On Fish Caught"))
	void K2_OnFishCaught(AActor* Fisher, FName FishID);

	/** Blueprint event when stock is depleted */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Fishing|Events", meta = (DisplayName = "On Spot Depleted"))
	void K2_OnSpotDepleted();

	/** Blueprint event when spot is restocked */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Fishing|Events", meta = (DisplayName = "On Restocked"))
	void K2_OnRestocked();

private:
	/** Currently active fishers */
	TSet<TWeakObjectPtr<AActor>> ActiveFishers;

	/** Initial stock snapshot for Reset() */
	TMap<FName, int32> InitialFishStock;

	/** Refill all fish stock to initial values */
	void Restock();

	/** Check stock depletion and fire events if needed */
	void CheckDepletion();
};
