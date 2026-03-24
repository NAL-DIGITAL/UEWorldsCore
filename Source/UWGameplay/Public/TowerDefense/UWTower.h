// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWTower.generated.h"

class UStaticMeshComponent;
class USceneComponent;
class USphereComponent;

UENUM(BlueprintType)
enum class EUWTowerType : uint8
{
	/** Fires projectiles at single targets */
	Projectile,
	/** Deals area-of-effect damage */
	AOE,
	/** Slows enemies in range */
	Slow,
	/** Buffs nearby friendly towers */
	Buff,
	/** Heals nearby friendly units or generates resources */
	Support
};

UENUM(BlueprintType)
enum class EUWTargetPriority : uint8
{
	/** Target the nearest enemy */
	Nearest,
	/** Target the enemy with the most health */
	Strongest,
	/** Target the enemy with the least health */
	Weakest,
	/** Target the enemy closest to the end of the lane */
	First
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWTowerActionDelegate, AUWTower*, Tower, AActor*, Target, float, Value);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWTowerUpgradeDelegate, AUWTower*, Tower, int32, NewLevel);

/**
 * AUWTower - A tower defense tower built on UWPrimitive.
 * Extends the basic AUWTowerBase with typed behavior (Projectile, AOE, Slow, Buff, Support),
 * upgrade cost arrays, target priority, and signal integration.
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWTower : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWTower();

	// ========== Components ==========

	/** Tower body mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> TowerMesh;

	/** Point where projectiles or effects originate */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> MuzzlePoint;

	/** Detection range sphere */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> DetectionRange;

	// ========== Tower Configuration ==========

	/** Type of tower */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Tower|Config")
	EUWTowerType TowerType = EUWTowerType::Projectile;

	/** Attack range */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tower|Stats", meta = (ClampMin = "100.0"))
	float Range = 1500.0f;

	/** Attacks per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tower|Stats", meta = (ClampMin = "0.01"))
	float FireRate = 1.0f;

	/** Base damage per attack */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tower|Stats", meta = (ClampMin = "0.0"))
	float Damage = 25.0f;

	/** Projectile class to spawn (for Projectile type) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Tower|Combat")
	TSubclassOf<AActor> ProjectileClass;

	/** Current upgrade level (0 = base, max 3) */
	UPROPERTY(ReplicatedUsing = OnRep_UpgradeLevel, BlueprintReadOnly, Category = "UW Tower|Upgrade")
	int32 UpgradeLevel = 0;

	/** Cost for each upgrade level (index 0 = upgrade to level 1, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tower|Upgrade")
	TArray<int32> UpgradeCosts;

	/** Target selection priority */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tower|Combat")
	EUWTargetPriority TargetPriority = EUWTargetPriority::Nearest;

	/** AOE radius (for AOE tower type) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tower|Stats", meta = (ClampMin = "0.0", EditCondition = "TowerType == EUWTowerType::AOE"))
	float AOERadius = 300.0f;

	/** Slow percentage (for Slow tower type, 0-1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tower|Stats", meta = (ClampMin = "0.0", ClampMax = "1.0", EditCondition = "TowerType == EUWTowerType::Slow"))
	float SlowPercent = 0.3f;

	/** Slow duration in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tower|Stats", meta = (ClampMin = "0.1", EditCondition = "TowerType == EUWTowerType::Slow"))
	float SlowDuration = 2.0f;

	/** Buff multiplier (for Buff tower type) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tower|Stats", meta = (ClampMin = "1.0", EditCondition = "TowerType == EUWTowerType::Buff"))
	float BuffMultiplier = 1.25f;

	/** Rotation speed toward target (degrees/sec) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tower|Stats", meta = (ClampMin = "1.0"))
	float TurnSpeed = 360.0f;

	// ========== State ==========

	/** Currently tracked target */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentTarget, BlueprintReadOnly, Category = "UW Tower|State")
	TObjectPtr<AActor> CurrentTarget;

	/** Total kills by this tower */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW Tower|State")
	int32 TotalKills = 0;

	// ========== Functions ==========

	/** Upgrade the tower. Returns true if successful. */
	UFUNCTION(BlueprintCallable, Category = "UW Tower|Upgrade")
	bool UpgradeTower();

	/** Get the cost to upgrade to the next level (-1 if max) */
	UFUNCTION(BlueprintPure, Category = "UW Tower|Upgrade")
	int32 GetNextUpgradeCost() const;

	/** Check if the tower can be upgraded further */
	UFUNCTION(BlueprintPure, Category = "UW Tower|Upgrade")
	bool CanUpgrade() const;

	/** Get effective damage at current upgrade level */
	UFUNCTION(BlueprintPure, Category = "UW Tower|Stats")
	float GetEffectiveDamage() const;

	/** Get effective range at current upgrade level */
	UFUNCTION(BlueprintPure, Category = "UW Tower|Stats")
	float GetEffectiveRange() const;

	/** Report a kill to this tower */
	UFUNCTION(BlueprintCallable, Category = "UW Tower|Combat")
	void ReportKill();

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW Tower|Events")
	FUWTowerActionDelegate OnTowerFired;

	UPROPERTY(BlueprintAssignable, Category = "UW Tower|Events")
	FUWTowerUpgradeDelegate OnTowerUpgraded;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Tower|Events", meta = (DisplayName = "On Tower Attack"))
	void K2_OnTowerAttack(AActor* Target);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Tower|Events", meta = (DisplayName = "On Tower Upgraded"))
	void K2_OnTowerUpgraded(int32 NewLevel);

	UFUNCTION()
	void OnRep_CurrentTarget();

	UFUNCTION()
	void OnRep_UpgradeLevel();

private:
	/** Time since last attack */
	float TimeSinceLastAttack = 0.0f;

	/** Enemies currently in detection range */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> OverlappingEnemies;

	/** Find best target based on TargetPriority */
	AActor* FindBestTarget() const;

	/** Rotate toward target */
	void RotateTowardsTarget(float DeltaTime);

	/** Execute an attack */
	void Attack();

	/** Apply AOE damage around the target */
	void ApplyAOEDamage(AActor* Target);

	/** Apply slow to the target */
	void ApplySlowEffect(AActor* Target);

	/** Apply buff to nearby towers */
	void ApplyBuffToNearbyTowers();

	/** Update detection sphere radius */
	void UpdateDetectionRadius();

	/** Clean stale weak references */
	void CleanupOverlappingEnemies();

	UFUNCTION()
	void OnDetectionBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnDetectionEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);
};
