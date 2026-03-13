// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "UWDestructibleObject.generated.h"

class UStaticMeshComponent;
class UGeometryCollectionComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWObjectDestroyed, AUWDestructibleObject*, Object, const FUWDamageContext&, FinalHit);

/**
 * UWDestructibleObject - Primitive that can be damaged and destroyed.
 * Implements IUWDamageable for the damage pipeline.
 * Swaps meshes on destruction and optionally spawns drop actors.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWDestructibleObject : public AUWPrimitive, public IUWDamageable
{
	GENERATED_BODY()

public:
	AUWDestructibleObject();

	// ========== Components ==========

	/** Network optimization component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	/** Mesh shown while intact */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> IntactMesh;

	/** Geometry collection shown after destruction */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UGeometryCollectionComponent> DestroyedMesh;

	// ========== Health ==========

	/** Maximum health of the object */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Destructible|Health", meta = (ClampMin = "1.0"))
	float MaxHealth = 100.0f;

	/** Current health (replicated) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Destructible|Health", ReplicatedUsing = OnRep_CurrentHealth)
	float CurrentHealth;

	/** Get health as a percentage (0-1) */
	UFUNCTION(BlueprintPure, Category = "UW Destructible|Health")
	float GetHealthPercent() const { return MaxHealth > 0.0f ? FMath::Clamp(CurrentHealth / MaxHealth, 0.0f, 1.0f) : 0.0f; }

	/** Is the object destroyed? */
	UFUNCTION(BlueprintPure, Category = "UW Destructible|Health")
	bool IsDestroyed() const { return CurrentHealth <= 0.0f; }

	// ========== Drops ==========

	/** Actor classes to spawn when broken */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Destructible|Drops")
	TArray<TSubclassOf<AActor>> DropsOnBreak;

	// ========== Events ==========

	/** Called when the object is destroyed */
	UPROPERTY(BlueprintAssignable, Category = "UW Destructible|Events")
	FUWObjectDestroyed OnObjectDestroyed;

	// ========== IUWDamageable ==========

	virtual float ApplyDamage_Implementation(const FUWDamageContext& Context) override;
	virtual float GetResistance_Implementation(FGameplayTag DamageType) const override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Called when CurrentHealth replicates */
	UFUNCTION()
	void OnRep_CurrentHealth();

	/** Execute the destruction sequence */
	UFUNCTION(BlueprintCallable, Category = "UW Destructible|Control")
	void Break(const FUWDamageContext& FinalHit);

	/** Blueprint event for damage taken */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Destructible|Events", meta = (DisplayName = "On Damage Taken"))
	void K2_OnDamageTaken(float Damage, float RemainingHealth);

	/** Blueprint event for destruction */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Destructible|Events", meta = (DisplayName = "On Destroyed"))
	void K2_OnDestroyed(const FUWDamageContext& FinalHit);

private:
	/** Whether the object has already been broken */
	bool bIsBroken = false;

	/** Spawn drop actors at this location */
	void SpawnDrops();

	/** Swap visual meshes for destruction */
	void SwapMeshes();
};
