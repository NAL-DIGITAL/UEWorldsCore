// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWWeaponTypes.generated.h"

/** The weapon firing mechanism type */
UENUM(BlueprintType)
enum class EUWWeaponType : uint8
{
	Hitscan    UMETA(DisplayName = "Hitscan"),
	Projectile UMETA(DisplayName = "Projectile"),
	Melee      UMETA(DisplayName = "Melee"),
	Beam       UMETA(DisplayName = "Beam")
};

/** Fire mode that dictates shot pattern */
UENUM(BlueprintType)
enum class EUWFireMode : uint8
{
	Single UMETA(DisplayName = "Single"),
	Burst  UMETA(DisplayName = "Burst"),
	Auto   UMETA(DisplayName = "Auto")
};

/** Equipment slot for the weapon */
UENUM(BlueprintType)
enum class EUWWeaponSlot : uint8
{
	Primary   UMETA(DisplayName = "Primary"),
	Secondary UMETA(DisplayName = "Secondary"),
	Melee     UMETA(DisplayName = "Melee"),
	Special   UMETA(DisplayName = "Special")
};

/**
 * Static weapon statistics defined by the weapon data asset.
 * These are read-only at runtime; modifiers stack on top.
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWWeaponStats
{
	GENERATED_BODY()

	/** Base damage per shot */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Weapon|Stats", meta = (ClampMin = "0.0"))
	float Damage = 25.0f;

	/** Shots per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Weapon|Stats", meta = (ClampMin = "0.01"))
	float FireRate = 10.0f;

	/** Maximum range for hitscan traces (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Weapon|Stats", meta = (ClampMin = "0.0"))
	float Range = 10000.0f;

	/** Spread cone half-angle in degrees */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Weapon|Stats", meta = (ClampMin = "0.0"))
	float Spread = 1.0f;

	/** Recoil applied to camera pitch per shot (degrees) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Weapon|Stats")
	float RecoilPitch = 1.0f;

	/** Recoil applied to camera yaw per shot (degrees) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Weapon|Stats")
	float RecoilYaw = 0.3f;

	/** Number of rounds per magazine */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Weapon|Stats", meta = (ClampMin = "1"))
	int32 MagazineSize = 30;

	/** Time in seconds to reload */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Weapon|Stats", meta = (ClampMin = "0.0"))
	float ReloadTime = 2.0f;

	/** Number of shots per burst (only used when FireMode == Burst) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Weapon|Stats", meta = (ClampMin = "1"))
	int32 BurstCount = 3;

	/** Headshot damage multiplier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Weapon|Stats", meta = (ClampMin = "1.0"))
	float HeadshotMultiplier = 2.0f;

	/** Gameplay tag identifying the damage type */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Weapon|Stats")
	FGameplayTag DamageType;
};

/**
 * Runtime mutable weapon state (ammo, reload, firing).
 * Replicated from server to clients.
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWWeaponState
{
	GENERATED_BODY()

	/** Rounds remaining in the current magazine */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Weapon|State")
	int32 CurrentAmmo = 0;

	/** Rounds held in reserve (not in magazine) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Weapon|State")
	int32 ReserveAmmo = 0;

	/** True while the reload timer is active */
	UPROPERTY(BlueprintReadOnly, Category = "UW Weapon|State")
	bool bIsReloading = false;

	/** True while the weapon is actively firing */
	UPROPERTY(BlueprintReadOnly, Category = "UW Weapon|State")
	bool bIsFiring = false;

	/** World time of the last shot fired */
	UPROPERTY(BlueprintReadOnly, Category = "UW Weapon|State")
	float LastFireTime = 0.0f;

	/** World time when reload began */
	UPROPERTY(BlueprintReadOnly, Category = "UW Weapon|State")
	float ReloadStartTime = 0.0f;
};
