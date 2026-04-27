// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/UWWeaponTypes.h"
#include "UWWeaponComponent.generated.h"

class UUWWeaponData;
class AUWProjectile;

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWOnFired);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWOnReloadStart);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWOnReloadEnd);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnWeaponSwitched, EUWWeaponSlot, NewSlot);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnAmmoChanged, int32, CurrentAmmo, int32, ReserveAmmo);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnHit, const FHitResult&, HitResult);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FUWOnDamageDealt, AActor*, DamagedActor, float, DamageAmount, const FGameplayTag&, DamageType, AActor*, Instigator);

/**
 * UWWeaponComponent - Gives an actor ranged and melee weapon capabilities.
 * Manages weapon slots, firing, reloading, and ammo state.
 * Replicates weapon state from server to all clients.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWCOMBAT_API UUWWeaponComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWWeaponComponent();

	// ========== Weapon Slots ==========

	/** Weapons equipped in each slot */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Combat|Weapons")
	TMap<EUWWeaponSlot, TObjectPtr<UUWWeaponData>> EquippedWeapons;

	/** Currently active weapon slot */
	UPROPERTY(BlueprintReadOnly, Category = "UW Combat|Weapons", ReplicatedUsing = OnRep_CurrentSlot)
	EUWWeaponSlot CurrentSlot = EUWWeaponSlot::Primary;

	/** Runtime state of the current weapon (ammo, reload, etc.) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Combat|State", ReplicatedUsing = OnRep_WeaponState)
	FUWWeaponState CurrentWeaponState;

	/** Bone names recognized as headshots (case-insensitive matching) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Weapons")
	TArray<FName> HeadBoneNames = { FName("head"), FName("Head"), FName("head_jnt"), FName("Head_jnt"), FName("Bip01_Head"), FName("head_bone") };

	// ========== Public Functions ==========

	/** Begin firing the current weapon. Handles auto/single/burst modes. */
	UFUNCTION(BlueprintCallable, Category = "UW Combat|Actions")
	void StartFire();

	/** Stop firing (releases auto-fire or cancels burst). */
	UFUNCTION(BlueprintCallable, Category = "UW Combat|Actions")
	void StopFire();

	/** Begin reload on the current weapon. */
	UFUNCTION(BlueprintCallable, Category = "UW Combat|Actions")
	void Reload();

	/** Switch to a different weapon slot. */
	UFUNCTION(BlueprintCallable, Category = "UW Combat|Actions")
	void SwitchWeapon(EUWWeaponSlot Slot);

	/** Equip a weapon data asset into a slot. */
	UFUNCTION(BlueprintCallable, Category = "UW Combat|Actions")
	void EquipWeapon(EUWWeaponSlot Slot, UUWWeaponData* Data);

	/** Remove a weapon from a slot. */
	UFUNCTION(BlueprintCallable, Category = "UW Combat|Actions")
	void UnequipWeapon(EUWWeaponSlot Slot);

	/** Returns the stats of the currently equipped weapon. */
	UFUNCTION(BlueprintPure, Category = "UW Combat|Query")
	FUWWeaponStats GetCurrentWeaponStats() const;

	/** Returns the weapon data for the currently equipped weapon (may be null). */
	UFUNCTION(BlueprintPure, Category = "UW Combat|Query")
	UUWWeaponData* GetCurrentWeaponData() const;

	/** True if the current weapon can fire right now. */
	UFUNCTION(BlueprintPure, Category = "UW Combat|Query")
	bool CanFire() const;

	// ========== Events ==========

	/** Broadcast each time a shot is fired */
	UPROPERTY(BlueprintAssignable, Category = "UW Combat|Events")
	FUWOnFired OnFired;

	/** Broadcast when reload begins */
	UPROPERTY(BlueprintAssignable, Category = "UW Combat|Events")
	FUWOnReloadStart OnReloadStart;

	/** Broadcast when reload completes */
	UPROPERTY(BlueprintAssignable, Category = "UW Combat|Events")
	FUWOnReloadEnd OnReloadEnd;

	/** Broadcast when the active weapon slot changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Combat|Events")
	FUWOnWeaponSwitched OnWeaponSwitched;

	/** Broadcast when ammo counts change */
	UPROPERTY(BlueprintAssignable, Category = "UW Combat|Events")
	FUWOnAmmoChanged OnAmmoChanged;

	/** Broadcast when a hitscan or melee attack hits something */
	UPROPERTY(BlueprintAssignable, Category = "UW Combat|Events")
	FUWOnHit OnHitTarget;

	/** Broadcast when damage is successfully applied to an actor */
	UPROPERTY(BlueprintAssignable, Category = "UW Combat|Events")
	FUWOnDamageDealt OnDamageDealt;

	// ========== Blueprint Implementable Events ==========

	/** Called on each shot fired (Blueprint override) */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Combat|Events", meta = (DisplayName = "On Fired"))
	void K2_OnFired();

	/** Called when a hitscan/melee trace hits an actor (Blueprint override) */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Combat|Events", meta = (DisplayName = "On Hit"))
	void K2_OnHit(const FHitResult& HitResult);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ========== Server RPCs ==========

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerStartFire();

	UFUNCTION(Server, Reliable)
	void ServerStopFire();

	UFUNCTION(Server, Reliable)
	void ServerReload();

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerSwitchWeapon(EUWWeaponSlot Slot);

	// ========== Replication Callbacks ==========

	UFUNCTION()
	void OnRep_CurrentSlot();

	UFUNCTION()
	void OnRep_WeaponState();

	// ========== Internal ==========

	/** Execute a single shot with the current weapon. */
	void Fire();

	/** Perform a hitscan line trace from the camera. */
	void PerformHitscan();

	/** Spawn a projectile actor. */
	void SpawnProjectile();

	/** Perform a melee sphere sweep. */
	void PerformMelee();

	/** Apply camera recoil to the owning controller. */
	void ApplyRecoil();

	/** Timer callback that completes a reload. */
	void HandleReloadComplete();

	/** Get the viewpoint (camera location + rotation) for tracing. */
	bool GetViewPoint(FVector& OutLocation, FRotator& OutRotation) const;

	/** Apply spread to a direction vector. */
	FVector ApplySpread(const FVector& Direction, float SpreadAngle) const;

	/** Apply damage to a hit actor via IUWDamageable or fallback. */
	void ApplyDamageToHitActor(AActor* HitActor, float DamageAmount, const FHitResult& HitResult, const FGameplayTag& DamageType);

private:
	/** True while the fire input is held down */
	bool bWantsToFire = false;

	/** Server-only: last time ServerStartFire was honored (for fire-rate cheat detection). */
	float LastServerFireTime = -1000.0f;

	/** Shots remaining in the current burst */
	int32 BurstShotsRemaining = 0;

	/** Timer handle for automatic / burst fire */
	FTimerHandle FireTimerHandle;

	/** Timer handle for reload */
	FTimerHandle ReloadTimerHandle;

	/** Fire timer callback for auto and burst */
	void OnFireTimer();

	/** Initialize weapon state when equipping or switching */
	void InitializeWeaponState(UUWWeaponData* WeaponData);
};
