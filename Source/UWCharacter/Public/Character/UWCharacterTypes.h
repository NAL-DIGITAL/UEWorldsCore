// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Types/UWDamageTypes.h"
#include "UWCharacterTypes.generated.h"

/**
 * Character metric (health, stamina, mana, etc.)
 */
USTRUCT(BlueprintType)
struct UWCHARACTER_API FUWCharacterMetric
{
	GENERATED_BODY()

	/** Metric identifier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName MetricName;

	/** Current value */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float CurrentValue = 100.0f;

	/** Maximum value */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0"))
	float MaxValue = 100.0f;

	/** Minimum value */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MinValue = 0.0f;

	/** Regeneration rate per second (0 = no regen) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float RegenRate = 0.0f;

	/** Delay before regeneration starts after damage */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0"))
	float RegenDelay = 0.0f;

	/** If true, metric is replicated */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bReplicated = true;

	float GetPercent() const { return MaxValue > 0.0f ? CurrentValue / MaxValue : 0.0f; }
	bool IsEmpty() const { return CurrentValue <= MinValue; }
	bool IsFull() const { return CurrentValue >= MaxValue; }
};

/**
 * How a modifier combines with others
 */
UENUM(BlueprintType)
enum class EUWModifierOp : uint8
{
	Additive        UMETA(DisplayName = "Additive (+)"),
	Multiplicative  UMETA(DisplayName = "Multiplicative (x)"),
	Override        UMETA(DisplayName = "Override (=)")
};

/**
 * Active state modifier on character
 */
USTRUCT(BlueprintType)
struct UWCHARACTER_API FUWActiveModifier
{
	GENERATED_BODY()

	/** Source primitive that applied this modifier */
	UPROPERTY(BlueprintReadOnly)
	TWeakObjectPtr<AActor> Source;

	/** Modifier identifier */
	UPROPERTY(BlueprintReadOnly)
	FName ModifierID;

	/** Affected metric */
	UPROPERTY(BlueprintReadOnly)
	FName AffectedMetric;

	/** Modifier value */
	UPROPERTY(BlueprintReadOnly)
	float ModifierValue = 0.0f;

	/** Time remaining (-1 = permanent) */
	UPROPERTY(BlueprintReadOnly)
	float TimeRemaining = -1.0f;

	/** Stack count */
	UPROPERTY(BlueprintReadOnly)
	int32 StackCount = 1;

	/** GameplayTags for this modifier */
	UPROPERTY(BlueprintReadOnly)
	FGameplayTagContainer ModifierTags;

	/** How this modifier combines with others */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EUWModifierOp Operation = EUWModifierOp::Additive;

	/** Priority for override resolution (higher wins) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Priority = 0;

	/** Maximum stacks (0 = unlimited) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 MaxStackCount = 0;

	/** Only active when owner has these tags */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTagContainer ConditionalTags;
};

/**
 * Character interaction capability
 */
UENUM(BlueprintType)
enum class EUWInteractionCapability : uint8
{
	/** Can interact with anything */
	Full,
	/** Can only observe, not interact */
	ObserveOnly,
	/** Cannot interact at all */
	Disabled
};

/**
 * Character death state
 * @deprecated Use FGameplayTag CharacterLifeState with UWTags::State_Character_* instead
 */
UENUM(BlueprintType, meta=(DeprecatedNode, DeprecationMessage="Use FGameplayTag CharacterLifeState instead"))
enum class EUWDeathState : uint8
{
	Alive       UMETA(Hidden),
	Dying       UMETA(Hidden),
	Dead        UMETA(Hidden),
	Respawning  UMETA(Hidden)
};

/**
 * Character metric change event data
 */
USTRUCT(BlueprintType)
struct UWCHARACTER_API FUWMetricChangeInfo
{
	GENERATED_BODY()

	/** Metric that changed */
	UPROPERTY(BlueprintReadOnly)
	FName MetricName;

	/** Previous value */
	UPROPERTY(BlueprintReadOnly)
	float OldValue = 0.0f;

	/** New value */
	UPROPERTY(BlueprintReadOnly)
	float NewValue = 0.0f;

	/** Delta (NewValue - OldValue) */
	UPROPERTY(BlueprintReadOnly)
	float Delta = 0.0f;

	/** Actor that caused the change (can be null) */
	UPROPERTY(BlueprintReadOnly)
	TWeakObjectPtr<AActor> Causer;

	/** Was this change from damage? */
	UPROPERTY(BlueprintReadOnly)
	bool bWasDamage = false;
};

/**
 * Character mesh mode (modular ALSXT skeleton vs single VRM mesh)
 */
UENUM(BlueprintType)
enum class EUWCharacterMeshMode : uint8
{
	/** Standard ALSXT modular skeleton with 22 mesh slots */
	Modular  UMETA(DisplayName = "Modular (Epic Skeleton)"),
	/** Single VRM mesh with IK retargeting */
	VRM      UMETA(DisplayName = "VRM (Single Mesh)")
};

/** Delegate for metric changes */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWMetricChangedDelegate, class AUWCharacter*, Character, const FUWMetricChangeInfo&, ChangeInfo);

/** Delegate for death */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWCharacterDeathDelegate, class AUWCharacter*, Character, const FUWDeathContext&, DeathContext);

/** Delegate for modifier applied/removed */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWModifierDelegate, class AUWCharacter*, Character, const FUWActiveModifier&, Modifier);
