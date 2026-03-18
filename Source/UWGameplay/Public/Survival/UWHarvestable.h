// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "UWHarvestable.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class USceneComponent;

/**
 * Type of resource this harvestable contains.
 */
UENUM(BlueprintType)
enum class EUWResourceType : uint8
{
	Wood,
	Stone,
	Ore,
	Plant,
	Fiber,
	Water,
	Custom
};

/**
 * State of the harvestable resource node.
 */
UENUM(BlueprintType)
enum class EUWHarvestState : uint8
{
	Full,
	Partial,
	Depleted,
	Regrowing
};

// Delegates
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWHarvestedDelegate, AActor*, Harvester, int32, Amount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWDepletedDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWRegrownDelegate);

/**
 * Resource node (tree, rock, ore deposit) that yields items when harvested.
 * Supports tool requirements, regrowth, and bonus drops.
 */
UCLASS()
class UWGAMEPLAY_API AUWHarvestable : public AActor
{
	GENERATED_BODY()

public:
	AUWHarvestable();

	// ========== Components ==========

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Harvest")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Harvest")
	TObjectPtr<UStaticMeshComponent> ResourceMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Harvest")
	TObjectPtr<USphereComponent> InteractionCollision;

	// ========== Properties ==========

	/** Type of resource */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Harvest")
	EUWResourceType ResourceType = EUWResourceType::Wood;

	/** Gameplay tag identifying this specific resource (e.g. UW.Resource.Wood.Oak) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Harvest")
	FGameplayTag ResourceTag;

	/** Maximum resource units in this node */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Harvest", meta = (ClampMin = "1"))
	int32 MaxResources = 5;

	/** Current resource units remaining (replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentResources, BlueprintReadOnly, Category = "UW|Harvest")
	int32 CurrentResources = 5;

	/** Resources harvested per hit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Harvest", meta = (ClampMin = "1"))
	int32 HarvestAmount = 1;

	/** Time in seconds per harvest hit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Harvest", meta = (ClampMin = "0.0"))
	float HarvestTime = 0.5f;

	/** Required tool tag (empty = hand harvest allowed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Harvest")
	FGameplayTag RequiredToolTag;

	/** Whether this resource regrows after depletion */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Harvest")
	bool bRegrows = true;

	/** Time in seconds before regrowth starts after depletion */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Harvest", meta = (ClampMin = "0.0", EditCondition = "bRegrows"))
	float RegrowTime = 60.0f;

	/** Amount regrown per regrow tick */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Harvest", meta = (ClampMin = "1", EditCondition = "bRegrows"))
	int32 RegrowAmount = 1;

	/** Interval between regrow ticks */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Harvest", meta = (ClampMin = "1.0", EditCondition = "bRegrows"))
	float RegrowInterval = 10.0f;

	/** Item ID to drop on harvest */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Harvest")
	FName ItemDropID;

	/** Chance (0-1) for a bonus drop */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Harvest", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BonusDropChance = 0.1f;

	/** Item ID for bonus drops */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Harvest")
	FName BonusDropID;

	/** Current harvest state (replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_HarvestState, BlueprintReadOnly, Category = "UW|Harvest")
	EUWHarvestState HarvestState = EUWHarvestState::Full;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWHarvestedDelegate OnHarvested;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWDepletedDelegate OnDepleted;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWRegrownDelegate OnRegrown;

	// ========== Functions ==========

	/** Attempt to harvest this node. Returns the number of resources harvested (0 if failed). */
	UFUNCTION(BlueprintCallable, Category = "UW|Harvest")
	int32 TryHarvest(AActor* Harvester, FGameplayTag ToolTag);

	/** Get the resource percentage (0-1) */
	UFUNCTION(BlueprintPure, Category = "UW|Harvest")
	float GetResourcePercent() const;

	/** Force-deplete this resource node */
	UFUNCTION(BlueprintCallable, Category = "UW|Harvest")
	void ForceDeplete();

	/** Force full regrowth immediately */
	UFUNCTION(BlueprintCallable, Category = "UW|Harvest")
	void ForceRegrow();

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	/** Timer handle for regrowth delay */
	FTimerHandle RegrowDelayTimerHandle;

	/** Timer handle for periodic regrowth ticks */
	FTimerHandle RegrowTickTimerHandle;

	/** Timer handle for harvest cooldown per actor */
	TMap<TWeakObjectPtr<AActor>, FTimerHandle> HarvestCooldowns;

	/** Start the regrowth process (delay then periodic ticks) */
	void StartRegrowth();

	/** Called after RegrowTime elapses, starts periodic regrow ticks */
	void BeginRegrowTicks();

	/** Called periodically to regrow resources */
	void RegrowTick();

	/** Update the harvest state based on current resources */
	void UpdateHarvestState();

	/** Update mesh visibility/scale based on harvest state */
	void UpdateVisuals();

	UFUNCTION()
	void OnRep_CurrentResources();

	UFUNCTION()
	void OnRep_HarvestState();
};
