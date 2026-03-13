// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWInventoryTypes.generated.h"

class UUWItem;
class UUWInventoryComponent;

/**
 * Item category
 */
UENUM(BlueprintType)
enum class EUWItemCategory : uint8
{
	/** Generic item */
	Generic,
	/** Equippable weapon */
	Weapon,
	/** Equippable armor */
	Armor,
	/** Consumable item */
	Consumable,
	/** Quest-related item */
	Quest,
	/** Crafting material */
	Material,
	/** Key or access item */
	Key,
	/** Currency */
	Currency,
	/** Miscellaneous */
	Misc
};

/**
 * Item rarity
 */
UENUM(BlueprintType)
enum class EUWItemRarity : uint8
{
	Common,
	Uncommon,
	Rare,
	Epic,
	Legendary,
	Unique
};

/**
 * Equipment slot type
 * @deprecated Use FGameplayTag with UWTags::Slot_* tags instead (e.g. UWTags::Slot_MainHand).
 */
UENUM(BlueprintType, meta = (DeprecatedNode, DeprecationMessage = "Use FGameplayTag SlotTag with UWTags::Slot_* tags instead."))
enum class EUWEquipmentSlot : uint8
{
	None        UMETA(Hidden),
	MainHand    UMETA(Hidden),
	OffHand     UMETA(Hidden),
	TwoHanded   UMETA(Hidden),
	Head        UMETA(Hidden),
	Chest       UMETA(Hidden),
	Hands       UMETA(Hidden),
	Legs        UMETA(Hidden),
	Feet        UMETA(Hidden),
	Accessory1  UMETA(Hidden),
	Accessory2  UMETA(Hidden),
	Back        UMETA(Hidden)
};

/**
 * Item stack in inventory
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWItemStack
{
	GENERATED_BODY()

	/** Item definition */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UUWItem> Item;

	/** Stack count */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0"))
	int32 Count = 0;

	/** Unique instance ID (for non-stackable items with durability etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGuid InstanceID;

	/** Current durability (if applicable, -1 = infinite) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Durability = -1.0f;

	/** Custom data for this stack */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FName, float> CustomData;

	bool IsValid() const { return Item != nullptr && Count > 0; }
	bool IsStackable() const;
	bool CanStackWith(const FUWItemStack& Other) const;
};

/**
 * Inventory slot
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWInventorySlot
{
	GENERATED_BODY()

	/** Slot index */
	UPROPERTY(BlueprintReadOnly)
	int32 SlotIndex = -1;

	/** Item stack in this slot */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FUWItemStack ItemStack;

	/** Is slot locked? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bLocked = false;

	/** Slot filter (only items with these tags allowed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTagContainer AllowedTags;

	bool IsEmpty() const { return !ItemStack.IsValid(); }
	bool CanAcceptItem(const UUWItem* InItem) const;
};

/**
 * Equipment slot entry (for replication - TMap not supported).
 * Uses FGameplayTag SlotTag for extensible slot identification.
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWEquipmentEntry
{
	GENERATED_BODY()

	/** Equipment slot tag (UW.Slot.MainHand, UW.Slot.Head, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTag SlotTag;

	/** Equipped item stack */
	UPROPERTY(BlueprintReadOnly)
	FUWItemStack ItemStack;

	FUWEquipmentEntry() {}
	FUWEquipmentEntry(FGameplayTag InSlotTag, const FUWItemStack& InStack)
		: SlotTag(InSlotTag), ItemStack(InStack) {}
};

/**
 * Item effect definition
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWItemEffect
{
	GENERATED_BODY()

	/** Effect type tag */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTag EffectType;

	/** Target metric (for metric effects) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName TargetMetric;

	/** Effect value */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Value = 0.0f;

	/** Duration (-1 = instant, 0 = permanent, >0 = timed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Duration = -1.0f;
};

/**
 * Item requirement
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWItemRequirement
{
	GENERATED_BODY()

	/** Required metric name */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName MetricName;

	/** Minimum value required */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MinValue = 0.0f;

	/** Required tag */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTag RequiredTag;

	/** Required item (key/quest item) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UUWItem> RequiredItem;
};

/** Delegate for inventory changes */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWInventoryChangedDelegate, UUWInventoryComponent*, Inventory, int32, SlotIndex, const FUWItemStack&, ItemStack);

/** Delegate for item used */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWItemUsedDelegate, UUWInventoryComponent*, Inventory, UUWItem*, Item, AActor*, User);

/** Delegate for item equipped (now uses FGameplayTag for slot) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FUWItemEquippedDelegate, UUWInventoryComponent*, Inventory, UUWItem*, Item, FGameplayTag, SlotTag, bool, bEquipped);
