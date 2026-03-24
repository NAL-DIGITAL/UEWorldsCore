// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWCompanionTypes.generated.h"

/**
 * Role that defines the companion's primary purpose and available behaviors.
 */
UENUM(BlueprintType)
enum class EUWCompanionRole : uint8
{
	/** Non-combat decorative/social companion */
	Pet          UMETA(DisplayName = "Pet"),
	/** Fights alongside the owner */
	Combat       UMETA(DisplayName = "Combat"),
	/** Can be ridden for fast travel */
	Mount        UMETA(DisplayName = "Mount"),
	/** Provides utility (carry items, light, detect traps, etc.) */
	Utility      UMETA(DisplayName = "Utility"),
	/** Pure cosmetic, no gameplay effect */
	Decorative   UMETA(DisplayName = "Decorative")
};

/**
 * Current behavioral state of the companion.
 */
UENUM(BlueprintType)
enum class EUWCompanionState : uint8
{
	Idle         UMETA(DisplayName = "Idle"),
	Following    UMETA(DisplayName = "Following"),
	Guarding     UMETA(DisplayName = "Guarding"),
	Attacking    UMETA(DisplayName = "Attacking"),
	Mounted      UMETA(DisplayName = "Mounted"),
	Resting      UMETA(DisplayName = "Resting"),
	Dead         UMETA(DisplayName = "Dead")
};

/**
 * Emotional state that affects companion animations and behavior thresholds.
 */
UENUM(BlueprintType)
enum class EUWCompanionMood : uint8
{
	Happy        UMETA(DisplayName = "Happy"),
	Neutral      UMETA(DisplayName = "Neutral"),
	Sad          UMETA(DisplayName = "Sad"),
	Angry        UMETA(DisplayName = "Angry"),
	Scared       UMETA(DisplayName = "Scared"),
	Hungry       UMETA(DisplayName = "Hungry")
};

/**
 * FUWCompanionStats — runtime stats for a companion instance.
 * Base values come from FUWCompanionDefinition; these are the live mutable copy.
 */
USTRUCT(BlueprintType)
struct UWAI_API FUWCompanionStats
{
	GENERATED_BODY()

	/** Maximum health pool */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Stats", meta = (ClampMin = "1.0"))
	float MaxHealth = 100.0f;

	/** Current health */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Stats", meta = (ClampMin = "0.0"))
	float CurrentHealth = 100.0f;

	/** Damage dealt per attack (Combat role primarily) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Stats", meta = (ClampMin = "0.0"))
	float AttackDamage = 10.0f;

	/** Base movement speed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Stats", meta = (ClampMin = "0.0"))
	float MoveSpeed = 500.0f;

	/** Maximum stamina (for mounts — drains while sprinting) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Stats", meta = (ClampMin = "0.0"))
	float StaminaMax = 100.0f;

	/** Current stamina */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Stats", meta = (ClampMin = "0.0"))
	float StaminaCurrent = 100.0f;

	/** Loyalty level (0-100). Higher = more obedient, less likely to flee, faster response. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Stats", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float Loyalty = 50.0f;

	/** Hunger level (0-100). 100 = starving. Drains over time, restored by feeding. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Stats", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float Hunger = 0.0f;

	float GetHealthPercent() const { return MaxHealth > 0.0f ? CurrentHealth / MaxHealth : 0.0f; }
	float GetStaminaPercent() const { return StaminaMax > 0.0f ? StaminaCurrent / StaminaMax : 0.0f; }
	bool IsAlive() const { return CurrentHealth > 0.0f; }
};

/**
 * FUWCompanionDefinition — data-driven template for companion types.
 * Registered with UWCompanionSubsystem. Instances are spawned from these definitions.
 */
USTRUCT(BlueprintType)
struct UWAI_API FUWCompanionDefinition
{
	GENERATED_BODY()

	/** Unique identifier for this companion type (e.g. "Wolf", "Horse", "FireSprite") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Definition")
	FName CompanionID;

	/** Localized display name shown in UI */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Definition")
	FText DisplayName;

	/** Primary role determining available behaviors */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Definition")
	EUWCompanionRole Role = EUWCompanionRole::Pet;

	/** Baseline stats copied to each spawned instance */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Definition")
	FUWCompanionStats BaseStats;

	/** Actor class to spawn for this companion (must have UWCompanionComponent or it will be added) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Definition")
	TSubclassOf<AActor> CompanionClass;

	/** Whether this companion can be tamed from a wild state */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Taming")
	bool bTameable = false;

	/** Difficulty of taming (0 = trivial, 1 = very hard). Affects success chance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Taming", meta = (ClampMin = "0.0", ClampMax = "1.0", EditCondition = "bTameable"))
	float TamingDifficulty = 0.5f;

	/** Item required to tame (empty = no item needed, just proximity + interaction) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Taming", meta = (EditCondition = "bTameable"))
	FName TamingItemID;

	/** Whether this companion can be mounted */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Mount")
	bool bMountable = false;

	/** Socket name on the companion's skeletal mesh where the rider attaches */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Mount", meta = (EditCondition = "bMountable"))
	FName MountSocket = NAME_None;

	/** Movement speed when mounted (overrides base MoveSpeed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Mount", meta = (ClampMin = "0.0", EditCondition = "bMountable"))
	float MountMoveSpeed = 600.0f;

	/** Gameplay abilities/actions this companion can perform */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Definition")
	FGameplayTagContainer Abilities;
};
