// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Combat/UWWeaponTypes.h"
#include "UWWeaponData.generated.h"

class UStaticMesh;
class UAnimMontage;
class USoundBase;
class UNiagaraSystem;
class AUWProjectile;

/**
 * UWWeaponData - Primary data asset that defines a weapon's properties.
 * Designers create instances of this in the editor to configure weapons.
 */
UCLASS(BlueprintType)
class UEWORLDSGAMEPLAY_API UUWWeaponData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Unique identifier for this weapon */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW Weapon|Identity")
	FName WeaponID;

	/** Localized display name */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW Weapon|Identity")
	FText DisplayName;

	/** Firing mechanism type */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW Weapon|Config")
	EUWWeaponType WeaponType = EUWWeaponType::Hitscan;

	/** Fire mode (single, burst, auto) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW Weapon|Config")
	EUWFireMode FireMode = EUWFireMode::Auto;

	/** All numeric stats for this weapon */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW Weapon|Stats")
	FUWWeaponStats Stats;

	// ========== Visuals ==========

	/** Weapon mesh displayed in the world */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW Weapon|Visuals")
	TSoftObjectPtr<UStaticMesh> WeaponMesh;

	/** Montage played on the owning character when firing */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW Weapon|Animations")
	TSoftObjectPtr<UAnimMontage> FireMontage;

	/** Montage played on the owning character when reloading */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW Weapon|Animations")
	TSoftObjectPtr<UAnimMontage> ReloadMontage;

	// ========== Projectile ==========

	/** Projectile class to spawn (only used when WeaponType == Projectile) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW Weapon|Projectile")
	TSoftClassPtr<AUWProjectile> ProjectileClass;

	// ========== Audio ==========

	/** Sound played when firing */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW Weapon|Audio")
	TSoftObjectPtr<USoundBase> FireSound;

	/** Sound played when reloading */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW Weapon|Audio")
	TSoftObjectPtr<USoundBase> ReloadSound;

	// ========== VFX ==========

	/** Niagara system spawned at the muzzle on fire */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW Weapon|VFX")
	TSoftObjectPtr<UNiagaraSystem> MuzzleFlashVFX;

	/** Niagara system spawned at the impact point */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW Weapon|VFX")
	TSoftObjectPtr<UNiagaraSystem> ImpactVFX;

	// ========== Ammo ==========

	/** Maximum reserve ammo the weapon can carry */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW Weapon|Ammo", meta = (ClampMin = "0"))
	int32 MaxAmmo = 300;

	// ========== UPrimaryDataAsset Interface ==========

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId("UWWeapon", WeaponID);
	}
};
