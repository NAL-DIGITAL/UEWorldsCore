// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWVehicleHealthComponent.generated.h"

/**
 * Vehicle part definition — defines a damageable subsystem of a vehicle.
 * Inspired by EternalCrusadeResurrection's ECRVehicleHealthSet with 9 independent parts.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWVehiclePart
{
	GENERATED_BODY()

	/** Part identifier tag (e.g. UW.Vehicle.Part.Engine) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	FGameplayTag PartTag;

	/** Display name */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	FText DisplayName;

	/** Maximum health for this part */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle", meta = (ClampMin = "1.0"))
	float MaxHealth = 100.0f;

	/** Current health */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle")
	float CurrentHealth = 100.0f;

	/** Damage multiplier (parts with higher values are more vulnerable) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle", meta = (ClampMin = "0.0"))
	float DamageMultiplier = 1.0f;

	/** What happens when this part is destroyed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	FGameplayTag DestroyedEffect;

	/** Is this part currently functional? */
	bool IsFunctional() const { return CurrentHealth > 0.0f; }

	/** Get health as percentage (0-1) */
	float GetHealthPercent() const { return MaxHealth > 0.0f ? CurrentHealth / MaxHealth : 0.0f; }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnVehiclePartDamaged, FGameplayTag, PartTag, float, NewHealth, float, MaxHealth);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnVehiclePartDestroyed, FGameplayTag, PartTag);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnVehicleTotalDestruction);

/**
 * Component providing part-based vehicle health.
 * Attach to any vehicle actor to enable subsystem damage.
 *
 * Standard parts: Engine, Transmission, FuelTank, Wheels/Tracks, Armor, Weapons, Cockpit.
 * When parts are destroyed, they affect vehicle performance:
 * - Engine destroyed: no acceleration
 * - Transmission destroyed: reduced speed
 * - FuelTank destroyed: fuel leak (damage over time)
 * - Wheels destroyed: reduced handling
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWVehicleHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWVehicleHealthComponent();

	// --- Configuration ---

	/** All damageable parts of this vehicle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Vehicle|Health")
	TArray<FUWVehiclePart> Parts;

	/** Overall armor value — reduces all incoming part damage */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Vehicle|Health", meta = (ClampMin = "0.0"))
	float ArmorRating = 0.0f;

	// --- API ---

	/** Apply damage to a specific part. Returns actual damage dealt. */
	UFUNCTION(BlueprintCallable, Category = "UW Vehicle|Health")
	float DamagePart(FGameplayTag PartTag, float Damage, AActor* DamageInstigator = nullptr);

	/** Apply damage to the nearest part based on hit location. */
	UFUNCTION(BlueprintCallable, Category = "UW Vehicle|Health")
	float DamageAtLocation(FVector HitLocation, float Damage, AActor* DamageInstigator = nullptr);

	/** Apply damage distributed across all parts. */
	UFUNCTION(BlueprintCallable, Category = "UW Vehicle|Health")
	void DamageAll(float TotalDamage, AActor* DamageInstigator = nullptr);

	/** Repair a specific part. Returns actual healing. */
	UFUNCTION(BlueprintCallable, Category = "UW Vehicle|Health")
	float RepairPart(FGameplayTag PartTag, float HealAmount);

	/** Repair all parts to full health. */
	UFUNCTION(BlueprintCallable, Category = "UW Vehicle|Health")
	void RepairAll();

	// --- Queries ---

	/** Get a part by tag. Returns nullptr if not found. */
	UFUNCTION(BlueprintPure, Category = "UW Vehicle|Health")
	bool GetPart(FGameplayTag PartTag, FUWVehiclePart& OutPart) const;

	/** Is a specific part functional? */
	UFUNCTION(BlueprintPure, Category = "UW Vehicle|Health")
	bool IsPartFunctional(FGameplayTag PartTag) const;

	/** Get overall vehicle health as percentage (average of all parts). */
	UFUNCTION(BlueprintPure, Category = "UW Vehicle|Health")
	float GetOverallHealthPercent() const;

	/** Are all parts destroyed? */
	UFUNCTION(BlueprintPure, Category = "UW Vehicle|Health")
	bool IsFullyDestroyed() const;

	/** Get count of destroyed parts. */
	UFUNCTION(BlueprintPure, Category = "UW Vehicle|Health")
	int32 GetDestroyedPartCount() const;

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "UW Vehicle|Events")
	FOnVehiclePartDamaged OnPartDamaged;

	UPROPERTY(BlueprintAssignable, Category = "UW Vehicle|Events")
	FOnVehiclePartDestroyed OnPartDestroyed;

	UPROPERTY(BlueprintAssignable, Category = "UW Vehicle|Events")
	FOnVehicleTotalDestruction OnTotalDestruction;

protected:
	virtual void BeginPlay() override;

private:
	/** Find part index by tag. Returns -1 if not found. */
	int32 FindPartIndex(FGameplayTag PartTag) const;

	/** Initialize default parts if none configured. */
	void InitializeDefaultParts();
};
