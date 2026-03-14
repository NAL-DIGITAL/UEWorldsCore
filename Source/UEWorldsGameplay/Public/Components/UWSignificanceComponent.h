// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "SignificanceManager.h"
#include "UWSignificanceComponent.generated.h"

// ========== Significance Tier ==========

/** Significance tier used to drive tick rate and LOD behavior */
UENUM(BlueprintType)
enum class EUWSignificanceTier : uint8
{
	/** Always ticks at full rate — never throttled */
	Critical	UMETA(DisplayName = "Critical"),
	/** High significance — minor tick reduction */
	High		UMETA(DisplayName = "High"),
	/** Medium significance — moderate tick reduction */
	Medium		UMETA(DisplayName = "Medium"),
	/** Low significance — aggressive tick reduction */
	Low			UMETA(DisplayName = "Low"),
	/** Dormant — actor is effectively sleeping */
	Dormant		UMETA(DisplayName = "Dormant")
};

// ========== Delegate ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FUWSignificanceChangedDelegate,
	float, OldValue,
	float, NewValue,
	EUWSignificanceTier, NewTier
);

// ========== Tier Config ==========

/** Per-tier tick interval multiplier */
USTRUCT(BlueprintType)
struct FUWSignificanceTierConfig
{
	GENERATED_BODY()

	/** Significance threshold — values at or above this map to the tier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Significance", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Threshold = 0.0f;

	/** Tick interval multiplier applied to the owning actor (1.0 = default rate) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Significance", meta = (ClampMin = "0.01"))
	float TickIntervalMultiplier = 1.0f;
};

// ========== UWSignificanceComponent ==========

/**
 * Wraps UE's built-in SignificanceManager to provide automatic distance-based
 * significance evaluation and tick-rate management for the owning actor.
 *
 * On BeginPlay the component registers the owner with USignificanceManager.
 * Each frame the manager evaluates significance via a distance-to-camera
 * function, and the component maps the result to a tier that controls
 * the owner's tick interval.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UEWORLDSGAMEPLAY_API UUWSignificanceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWSignificanceComponent();

	// ========== Configuration ==========

	/** Tag used to identify this object within the SignificanceManager */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Significance")
	FGameplayTag SignificanceTag;

	/** Base significance value when the actor is at distance zero */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Significance", meta = (ClampMin = "0.0"))
	float BaseSignificance = 1.0f;

	/** Maximum distance at which the actor is still considered significant. Beyond this the value is 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Significance", meta = (ClampMin = "1.0"))
	float MaxDistance = 10000.0f;

	/** If true, the component automatically adjusts the owning actor's tick interval based on tier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Significance")
	bool bAutoManageTick = true;

	/** Per-tier configuration. Index maps to EUWSignificanceTier ordinal. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Significance")
	TMap<EUWSignificanceTier, FUWSignificanceTierConfig> TierConfigs;

	// ========== Delegates ==========

	/** Broadcast when the significance value or tier changes */
	UPROPERTY(BlueprintAssignable, Category = "UW|Significance")
	FUWSignificanceChangedDelegate OnSignificanceChanged;

	// ========== Queries ==========

	/** Returns the last evaluated significance value (0..BaseSignificance) */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Significance")
	float GetCurrentSignificance() const { return CurrentSignificance; }

	/** Returns the current significance tier */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Significance")
	EUWSignificanceTier GetCurrentTier() const { return CurrentTier; }

	// ========== Static Helpers ==========

	/** Register an actor with a specific tag (convenience for external callers) */
	UFUNCTION(BlueprintCallable, Category = "UW|Significance", meta = (DefaultToSelf = "Actor"))
	static void RegisterWithTag(AActor* Actor, FGameplayTag Tag);

	/** Unregister all significance entries for an actor */
	UFUNCTION(BlueprintCallable, Category = "UW|Significance", meta = (DefaultToSelf = "Actor"))
	static void UnregisterAll(AActor* Actor);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Called by USignificanceManager each evaluation pass */
	float EvaluateSignificance(USignificanceManager::FManagedObjectInfo* ObjectInfo, const FTransform& Viewpoint) const;

	/** Called by USignificanceManager when significance changes */
	void PostSignificanceUpdate(USignificanceManager::FManagedObjectInfo* ObjectInfo, float OldSignificance, float NewSignificance, bool bFinal);

	/** Register the owning actor with the significance manager */
	void RegisterOwner();

	/** Unregister the owning actor from the significance manager */
	void UnregisterOwner();

	/** Map a significance value to the appropriate tier */
	EUWSignificanceTier CalculateTier(float Significance) const;

	/** Apply the tick interval for the given tier to the owning actor */
	void ApplyTickInterval(EUWSignificanceTier Tier);

	/** Populate TierConfigs with sensible defaults if empty */
	void InitializeDefaultTierConfigs();

	float CurrentSignificance = 0.0f;
	EUWSignificanceTier CurrentTier = EUWSignificanceTier::Critical;
	bool bIsRegistered = false;
};
