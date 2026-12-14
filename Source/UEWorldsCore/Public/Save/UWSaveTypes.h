// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWSaveTypes.generated.h"

class UUWItem;
class UUWQuest;
class UUWPrimitive;

// Legacy: The domain-specific structs below (FUWSavedMetric, FUWSavedItemStack,
// FUWSavedInventory, FUWSavedQuest, FUWSavedEconomy, etc.) will be
// moved to their respective modules in a future refactor. Each module will implement
// IUWModuleSaveable (see Save/IUWModuleSaveable.h) and own its serialization format.
// These structs remain as the concrete data format each module serializes.
//
// 2026-09-08: FUWSavedNPC, FUWSavedNPCGroup and FUWSavedDirectorState were REMOVED.
// The refactor above never reached them: no .cpp anywhere constructed, read or wrote
// them, and UUWSaveSubsystem::SaveWorldState/LoadWorldState never touched the three
// FUWSavedWorld fields that held them. They were a schema, not a feature - and a design
// elsewhere had already been costed on the assumption that NPC and director state
// survived a save. Living-NPC persistence is owned by UWLifeRules now (seed + command
// log); see plugins/NAL/UWLife/docs/DUPLICATES_AND_OWNERSHIP.md.

/**
 * Saved character metric
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWSavedMetric
{
	GENERATED_BODY()

	/** Metric name */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FName MetricName;

	/** Current value */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	float CurrentValue = 0.0f;

	/** Max value (may have been modified) */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	float MaxValue = 100.0f;

	/** Min value */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	float MinValue = 0.0f;

	/** Regeneration rate per second */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	float RegenRate = 0.0f;

	/** Delay before regeneration starts after damage */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	float RegenDelay = 0.0f;

	/** Whether this metric is replicated */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	bool bReplicated = false;
};

/**
 * Saved item stack
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWSavedItemStack
{
	GENERATED_BODY()

	/** Item asset path */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FSoftObjectPath ItemPath;

	/** Stack count */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	int32 Count = 0;

	/** Instance ID for non-stackable items */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FGuid InstanceID;

	/** Current durability */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	float Durability = -1.0f;

	/** Custom data */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	TMap<FName, float> CustomData;
};

/**
 * Saved inventory slot
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWSavedInventorySlot
{
	GENERATED_BODY()

	/** Slot index */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	int32 SlotIndex = -1;

	/** Item stack */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FUWSavedItemStack ItemStack;

	/** Is slot locked */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	bool bLocked = false;
};

/**
 * Saved equipment entry
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWSavedEquipment
{
	GENERATED_BODY()

	/** Equipment slot tag (UW.Slot.MainHand, etc.) */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FGameplayTag SlotTag;

	/** Equipped item */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FUWSavedItemStack ItemStack;
};

/**
 * Saved inventory data
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWSavedInventory
{
	GENERATED_BODY()

	/** All inventory slots */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	TArray<FUWSavedInventorySlot> Slots;

	/** Equipped items */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	TArray<FUWSavedEquipment> Equipment;

	/** Current weight */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	float CurrentWeight = 0.0f;
};

/**
 * Saved objective progress
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWSavedObjective
{
	GENERATED_BODY()

	/** Objective ID */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FName ObjectiveID;

	/** Current count */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	int32 CurrentCount = 0;

	/** Is completed */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	bool bCompleted = false;

	/** Is failed */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	bool bFailed = false;

	/** Is discovered */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	bool bDiscovered = true;

	/** Time remaining */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	float TimeRemaining = 0.0f;
};

/**
 * Saved quest instance
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWSavedQuest
{
	GENERATED_BODY()

	/** Quest asset path */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FSoftObjectPath QuestPath;

	/** Quest state (as uint8) */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	uint8 State = 0;

	/** Objective progress */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	TArray<FUWSavedObjective> Objectives;

	/** Time elapsed since start */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	float ElapsedTime = 0.0f;

	/** Time remaining (for timed quests) */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	float TimeRemaining = 0.0f;

	/** Current stage */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	int32 CurrentStage = 0;
};

/**
 * Saved quest data
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWSavedQuestData
{
	GENERATED_BODY()

	/** Active quests */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	TArray<FUWSavedQuest> ActiveQuests;

	/** Completed quest IDs (FName, trivially serializable) */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	TArray<FName> CompletedQuestIDs;

	/** Failed quest IDs (FName, trivially serializable) */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	TArray<FName> FailedQuestIDs;

	/** @deprecated Legacy completed quest paths — kept for backward compatibility with v1 saves.
	 *  New saves use CompletedQuestIDs above. */
	UPROPERTY(SaveGame)
	TArray<FSoftObjectPath> CompletedQuests;

	/** @deprecated Legacy failed quest paths — kept for backward compatibility with v1 saves. */
	UPROPERTY(SaveGame)
	TArray<FSoftObjectPath> FailedQuests;
};

/**
 * Saved character data
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWSavedCharacter
{
	GENERATED_BODY()

	/** Character class path */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FSoftClassPath CharacterClass;

	/** Character metrics */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	TArray<FUWSavedMetric> Metrics;

	/** Inventory data */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FUWSavedInventory Inventory;

	/** Quest data */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FUWSavedQuestData Quests;

	/** Character tags */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FGameplayTagContainer Tags;

	/** Transform in world */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FTransform Transform;

	/** Level/map name */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FName LevelName;
};

/**
 * Saved primitive state
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWSavedPrimitive
{
	GENERATED_BODY()

	/** Primitive unique ID */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FName PrimitiveID;

	/** Primitive state (as uint8) */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	uint8 State = 0;

	/** Custom data */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	TMap<FName, float> CustomData;

	/** Custom string data */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	TMap<FName, FString> CustomStringData;
};

/**
 * Saved currency entry — single currency's persisted state
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWSavedCurrencyEntry
{
	GENERATED_BODY()

	/** Currency identifier */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FName CurrencyID;

	/** Current balance */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	int64 Amount = 0;

	/** Total earned over lifetime */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	int64 LifetimeEarned = 0;

	/** Total spent over lifetime */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	int64 LifetimeSpent = 0;
};

/**
 * Saved economy data — persists currency balances, owned items, daily rewards, game passes
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWSavedEconomy
{
	GENERATED_BODY()

	/** Currency balances (structured entries, replaces legacy parallel arrays) */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	TArray<FUWSavedCurrencyEntry> Currencies;

	// --- Legacy parallel arrays (kept for backward compatibility with v1 saves) ---
	// These are only populated when loading old saves via UE property serialization.
	// IMPORTANT: Property names must match original names for v1 deserialization.
	// New saves use the Currencies array above; these are cleared after migration.

	UPROPERTY(SaveGame)
	TArray<FName> CurrencyIDs;

	UPROPERTY(SaveGame)
	TArray<int64> CurrencyAmounts;

	UPROPERTY(SaveGame)
	TArray<int64> CurrencyLifetimeEarned;

	UPROPERTY(SaveGame)
	TArray<int64> CurrencyLifetimeSpent;

	/**
	 * Migrate legacy parallel arrays into Currencies array.
	 * Called during save version migration from v1 to v2.
	 */
	void MigrateLegacyArrays()
	{
		if (CurrencyIDs.Num() > 0 && Currencies.Num() == 0)
		{
			const int32 Count = CurrencyIDs.Num();
			Currencies.Reserve(Count);
			for (int32 i = 0; i < Count; ++i)
			{
				FUWSavedCurrencyEntry Entry;
				Entry.CurrencyID = CurrencyIDs[i];
				Entry.Amount = (i < CurrencyAmounts.Num()) ? CurrencyAmounts[i] : 0;
				Entry.LifetimeEarned = (i < CurrencyLifetimeEarned.Num()) ? CurrencyLifetimeEarned[i] : 0;
				Entry.LifetimeSpent = (i < CurrencyLifetimeSpent.Num()) ? CurrencyLifetimeSpent[i] : 0;
				Currencies.Add(Entry);
			}

			// Clear legacy arrays after migration
			CurrencyIDs.Empty();
			CurrencyAmounts.Empty();
			CurrencyLifetimeEarned.Empty();
			CurrencyLifetimeSpent.Empty();
		}
	}

	/** Owned item IDs */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	TArray<FString> OwnedItems;

	/** Daily reward streak */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	int32 DailyStreak = 0;

	/** Last daily claim timestamp */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FDateTime LastDailyClaim;

	/** Owned game pass IDs */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	TArray<FString> OwnedGamePasses;

	/** Current subscription tier */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FName CurrentSubscription;

	/** Subscription expiration */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FDateTime SubscriptionExpires;

	/** Total amount spent on the current calendar day (all currencies, canonical value) */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	float TotalSpentToday = 0.0f;

	/** The date when TotalSpentToday was last reset (compared by calendar day) */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FDateTime CurrentSpendDate;
};

/**
 * Saved world data
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWSavedWorld
{
	GENERATED_BODY()

	/** World/level name */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FName WorldName;

	/** Saved primitives in this world */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	TArray<FUWSavedPrimitive> Primitives;

	/** World metrics */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	TMap<FName, float> WorldMetrics;
};

/**
 * Save game header
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWSaveHeader
{
	GENERATED_BODY()

	/** Save slot name */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FString SlotName;

	/** Player name */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FString PlayerName;

	/** Save timestamp */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FDateTime SaveTime;

	/** Total play time in seconds */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	float PlayTime = 0.0f;

	/** Current level name */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	FName CurrentLevel;

	/** Save version for compatibility */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	int32 SaveVersion = 1;

	/** Screenshot thumbnail (optional, as base64) */
	UPROPERTY(SaveGame, BlueprintReadWrite)
	TArray<uint8> Thumbnail;
};
