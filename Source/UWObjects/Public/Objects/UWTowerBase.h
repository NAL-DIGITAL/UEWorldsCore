// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "UWTowerBase.generated.h"

class USphereComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWTowerUpgradedDelegate, AUWTowerBase*, Tower, int32, NewLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWTargetAcquiredDelegate, AUWTowerBase*, Tower, AActor*, Target);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWTargetLostDelegate, AUWTowerBase*, Tower);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWTowerSoldDelegate, AUWTowerBase*, Tower, int32, RefundAmount);

/**
 * AUWTowerBase - Base tower actor for Tower Defense.
 * Targets overlapping enemies, rotates toward them, and attacks on cooldown.
 * Supports upgrades, selling, and optional projectile spawning.
 */
UCLASS(BlueprintType, Blueprintable)
class UWOBJECTS_API AUWTowerBase : public AActor
{
	GENERATED_BODY()

public:
	AUWTowerBase();

	// ========== Components ==========

	/** Tower visual mesh (root) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> TowerMesh;

	/** Point where projectiles or effects originate */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> MuzzlePoint;

	/** Sphere overlap for detecting enemies in range */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> DetectionRange;

	// ========== Tower Stats ==========

	/** Base attack range in units */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Tower|Stats", meta = (ClampMin = "100.0"))
	float AttackRange = 1500.0f;

	/** Base damage per attack */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Tower|Stats", meta = (ClampMin = "0.0"))
	float AttackDamage = 25.0f;

	/** Attacks per second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Tower|Stats", meta = (ClampMin = "0.01"))
	float AttackRate = 1.0f;

	/** Rotation speed in degrees per second for tracking targets */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Tower|Stats", meta = (ClampMin = "1.0"))
	float TurnSpeed = 360.0f;

	/** Tag identifying the tower type (e.g. UW.Tower.Arrow) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Tower|Identity")
	FGameplayTag TowerTypeTag;

	/** Optional projectile class to spawn on attack (if null, applies instant damage) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Tower|Combat")
	TSubclassOf<AActor> ProjectileClass;

	// ========== Upgrade ==========

	/** Current upgrade level (1 = base) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Tower|Upgrade", meta = (ClampMin = "1"))
	int32 UpgradeLevel = 1;

	/** Maximum upgrade level */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Tower|Upgrade", meta = (ClampMin = "1"))
	int32 MaxUpgradeLevel = 3;

	/** Damage multiplier per upgrade level (compounded) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Tower|Upgrade", meta = (ClampMin = "1.0"))
	float UpgradeDamageMultiplier = 1.5f;

	/** Range multiplier per upgrade level (compounded) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Tower|Upgrade", meta = (ClampMin = "1.0"))
	float UpgradeRangeMultiplier = 1.2f;

	// ========== Economy ==========

	/** Gold cost to place this tower */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Tower|Economy", meta = (ClampMin = "0"))
	int32 PlacementCost = 100;

	/** Gold cost per upgrade */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Tower|Economy", meta = (ClampMin = "0"))
	int32 UpgradeCost = 75;

	// ========== Target ==========

	/** Currently tracked target (replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentTarget, BlueprintReadOnly, Category = "UW Tower|Combat")
	TObjectPtr<AActor> CurrentTarget;

	// ========== Functions ==========

	/** Upgrade the tower by one level. Returns true if upgraded. */
	UFUNCTION(BlueprintCallable, Category = "UW Tower|Upgrade")
	bool Upgrade();

	/** Get sell value (60% of total invested cost) */
	UFUNCTION(BlueprintPure, Category = "UW Tower|Economy")
	int32 GetSellValue() const;

	/** Get effective attack range including upgrade multiplier */
	UFUNCTION(BlueprintPure, Category = "UW Tower|Stats")
	float GetEffectiveRange() const;

	/** Get effective attack damage including upgrade multiplier */
	UFUNCTION(BlueprintPure, Category = "UW Tower|Stats")
	float GetEffectiveDamage() const;

	/** Check if the tower can attack right now (cooldown check) */
	UFUNCTION(BlueprintPure, Category = "UW Tower|Combat")
	bool CanAttack() const;

	// ========== Events ==========

	/** Called when the tower is upgraded */
	UPROPERTY(BlueprintAssignable, Category = "UW Tower|Events")
	FUWTowerUpgradedDelegate OnTowerUpgraded;

	/** Called when the tower acquires a new target */
	UPROPERTY(BlueprintAssignable, Category = "UW Tower|Events")
	FUWTargetAcquiredDelegate OnTargetAcquired;

	/** Called when the tower loses its current target */
	UPROPERTY(BlueprintAssignable, Category = "UW Tower|Events")
	FUWTargetLostDelegate OnTargetLost;

	/** Called when the tower is sold */
	UPROPERTY(BlueprintAssignable, Category = "UW Tower|Events")
	FUWTowerSoldDelegate OnTowerSold;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event: tower attacked a target */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Tower|Events", meta = (DisplayName = "On Tower Attack"))
	void K2_OnTowerAttack(AActor* Target);

	/** Blueprint event: tower upgraded */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Tower|Events", meta = (DisplayName = "On Tower Upgraded"))
	void K2_OnTowerUpgraded(int32 NewLevel);

	/** Find the best target from overlapping enemies */
	virtual AActor* FindBestTarget() const;

	/** Smoothly rotate toward the current target */
	void RotateTowardsTarget(float DeltaTime);

	/** Execute an attack against the current target */
	void Attack();

	/** Called on client when CurrentTarget replicates */
	UFUNCTION()
	void OnRep_CurrentTarget();

	/** Overlap begin — enemy enters detection range */
	UFUNCTION()
	void OnDetectionBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep,
		const FHitResult& SweepResult);

	/** Overlap end — enemy leaves detection range */
	UFUNCTION()
	void OnDetectionEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

private:
	/** Time accumulated since last attack */
	float TimeSinceLastAttack = 0.0f;

	/** Total gold invested (for sell calculation) */
	int32 TotalInvestedCost = 0;

	/** Actors currently inside the detection sphere */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> OverlappingEnemies;

	/** Clean up invalid weak refs from the overlapping list */
	void CleanupOverlappingEnemies();

	/** Update the detection sphere radius to match effective range */
	void UpdateDetectionRadius();
};
