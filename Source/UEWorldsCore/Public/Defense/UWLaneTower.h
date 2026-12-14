// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interfaces/UWTeamMember.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"
#include "UWLaneTower.generated.h"

class UStaticMeshComponent;
class UUWTurretComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWTowerDamaged, float, NewHealth, AActor*, Instigator);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWTowerDestroyed, AUWLaneTower*, Tower);

/**
 * AUWLaneTower - a drop-in, team-aware, destructible tower.
 *
 * WHY: a reusable lane structure (MOBA tower, base defense turret, RTS outpost) that ANY
 * project can place. It owns a UUWTurretComponent for offense and implements the two core
 * interfaces so it both fights (IUWTeamMember tells the turret who is hostile) and can be
 * destroyed (IUWDamageable). Server-authoritative: all health mutation happens on authority.
 * Zero coupling to any specific game — only Engine + the two core interfaces.
 */
UCLASS(Blueprintable)
class UEWORLDSCORE_API AUWLaneTower : public AActor, public IUWTeamMember, public IUWDamageable
{
	GENERATED_BODY()

public:
	AUWLaneTower();

	// ========== Components ==========

	/** Visual + collision root. Replicates so clients see it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW Defense|Tower")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	/** The reusable lane-defender logic; reads this tower's team via IUWTeamMember. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW Defense|Tower")
	TObjectPtr<UUWTurretComponent> Turret;

	// ========== Replicated state ==========

	/** Owning team. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "UW Defense|Tower")
	int32 TeamId = 0;

	/** Current health. */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW Defense|Tower")
	float Health = 600.f;

	/** Max health. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "UW Defense|Tower", meta = (ClampMin = "1.0"))
	float MaxHealth = 600.f;

	// ========== Events ==========

	/** Fired (server) whenever the tower takes damage. */
	UPROPERTY(BlueprintAssignable, Category = "UW Defense|Tower")
	FUWTowerDamaged OnDamaged;

	/** Fired (server) right before the tower is destroyed. */
	UPROPERTY(BlueprintAssignable, Category = "UW Defense|Tower")
	FUWTowerDestroyed OnTowerDestroyed;

	// ========== API ==========

	/** Server: assign the tower's team. The turret reads it back through IUWTeamMember. */
	UFUNCTION(BlueprintCallable, Category = "UW Defense|Tower")
	void Configure(int32 InTeamId);

	UFUNCTION(BlueprintPure, Category = "UW Defense|Tower")
	bool IsAlive() const { return Health > 0.f; }

	UFUNCTION(BlueprintPure, Category = "UW Defense|Tower")
	float GetHealthFraction() const { return MaxHealth > 0.f ? FMath::Clamp(Health / MaxHealth, 0.f, 1.f) : 0.f; }

	// ========== IUWTeamMember ==========

	virtual int32 GetTeamId_Implementation() const override { return TeamId; }
	virtual void SetTeamId_Implementation(int32 NewTeamId) override { TeamId = NewTeamId; }
	virtual bool IsFriendly_Implementation(const AActor* OtherActor) const override;

	// ========== IUWDamageable ==========

	virtual float ApplyDamage_Implementation(const FUWDamageContext& Context) override;
	virtual float GetResistance_Implementation(FGameplayTag DamageType) const override { return 0.f; }
	virtual FGameplayTag GetHitZone_Implementation(FName BoneName) const override { return FGameplayTag(); }

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
