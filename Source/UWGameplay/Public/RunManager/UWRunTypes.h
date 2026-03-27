// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "GameplayEffect.h"
#include "Engine/Texture2D.h"
#include "UWRunTypes.generated.h"

// ============================================================================
// Enums
// ============================================================================

/**
 * State machine for a roguelike run lifecycle.
 *
 * Flow: None -> Lobby -> Running <-> PerkSelect -> BossRoom -> Extraction/Death -> Summary -> None
 */
UENUM(BlueprintType)
enum class EUWRunState : uint8
{
	/** No run active. */
	None,
	/** Pre-run lobby: loadout selection. */
	Lobby,
	/** Active gameplay inside a room. */
	Running,
	/** Between rooms: player picks an upgrade perk. */
	PerkSelect,
	/** Special boss encounter room. */
	BossRoom,
	/** Run completed successfully — player extracted. */
	Extraction,
	/** Player died, run failed. */
	Death,
	/** Post-run summary: stats display, meta-progression awards. */
	Summary
};

// ============================================================================
// Perk Option
// ============================================================================

/**
 * A single perk that the player can choose between rooms.
 * The Effect field allows direct integration with the Gameplay Ability System:
 * when a perk is selected, its GameplayEffect is applied to the player's ASC.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWPerkOption
{
	GENERATED_BODY()

	/** Unique identifier for this perk. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Run")
	FName PerkID;

	/** Display name shown in the perk selection UI. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Run")
	FText DisplayName;

	/** Longer description of the perk's effect. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Run")
	FText Description;

	/** Icon displayed in the perk selection UI. Soft pointer for lazy loading. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Run")
	TSoftObjectPtr<UTexture2D> Icon;

	/** Rarity tier: 0=Common, 1=Uncommon, 2=Rare, 3=Legendary. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Run", meta = (ClampMin = "0", ClampMax = "3"))
	int32 Rarity = 0;

	/** GAS effect to apply when this perk is selected. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Run")
	TSubclassOf<UGameplayEffect> Effect;

	/** Weight for selection probability (higher = more likely to appear). Defaults to 1.0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Run", meta = (ClampMin = "0.01"))
	float SelectionWeight = 1.0f;
};

// ============================================================================
// Run Configuration
// ============================================================================

/**
 * Configuration for a single run. Set this up before calling StartRun().
 * Defines room count, boss intervals, perk pool, difficulty scaling, etc.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWRunConfig
{
	GENERATED_BODY()

	/** Total rooms in the run (including boss rooms). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Run", meta = (ClampMin = "1"))
	int32 TotalRooms = 10;

	/** Boss room appears every N rooms. Set 0 to disable boss rooms. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Run", meta = (ClampMin = "0"))
	int32 BossRoomInterval = 5;

	/** Number of perk options presented per choice. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Run", meta = (ClampMin = "1", ClampMax = "10"))
	int32 PerksPerChoice = 3;

	/** Difficulty multiplier increase per room (additive). 0.1 = +10% per room. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Run", meta = (ClampMin = "0.0"))
	float DifficultyScalePerRoom = 0.1f;

	/** Pool of all perks that can appear during this run. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Run")
	TArray<FUWPerkOption> PerkPool;

	/** RNG seed. 0 = generate a random seed at run start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Run")
	int32 Seed = 0;

	/** Whether other players can join mid-run in co-op. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Run")
	bool bAllowCoopJoin = true;

	/** Save slot name for meta-progression persistence. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Run")
	FName MetaProgressionSaveSlot = "MetaProgression";

	/** Meta-currency earned per room cleared. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Run", meta = (ClampMin = "0"))
	int32 CurrencyPerRoom = 5;

	/** Meta-currency bonus for a successful extraction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Run", meta = (ClampMin = "0"))
	int32 ExtractionBonus = 50;
};

// ============================================================================
// Run Stats — accumulated during a single run
// ============================================================================

/**
 * Statistics accumulated during a single run.
 * Read-only from Blueprint; the subsystem updates these internally.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWRunStats
{
	GENERATED_BODY()

	/** Number of rooms cleared so far. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Run")
	int32 RoomsCleared = 0;

	/** Total enemies killed this run. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Run")
	int32 EnemiesKilled = 0;

	/** Total damage taken. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Run")
	float DamageTaken = 0.f;

	/** Total damage dealt. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Run")
	float DamageDealt = 0.f;

	/** Elapsed run time in seconds. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Run")
	float RunDuration = 0.f;

	/** IDs of perks the player chose during the run. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Run")
	TArray<FName> ChosenPerks;

	/** The seed used for this run (for replay / sharing). */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Run")
	int32 RunSeed = 0;

	/** True if the run ended in extraction (success). */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Run")
	bool bSuccessful = false;

	/** Meta-currency earned during this run. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Run")
	int32 CurrencyEarned = 0;
};

// ============================================================================
// Meta-Progression — persists across runs
// ============================================================================

/**
 * Persistent progression data that survives across runs.
 * Saved to a local save game slot and loaded at subsystem init.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWMetaProgression
{
	GENERATED_BODY()

	/** Total number of runs attempted. */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Run")
	int32 TotalRuns = 0;

	/** Number of runs that ended in successful extraction. */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Run")
	int32 SuccessfulRuns = 0;

	/** Meta-currency balance, earned from runs and spent on permanent upgrades. */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Run")
	int32 MetaCurrency = 0;

	/** Perk IDs that have been permanently unlocked (added to future perk pools). */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Run")
	TArray<FName> UnlockedPerks;

	/** Permanent upgrades purchased with meta-currency. UpgradeID -> Level. */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Run")
	TMap<FName, int32> PermanentUpgrades;

	/** Best stats across all runs. */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Run")
	int32 BestRoomsCleared = 0;

	/** Fastest successful run time (seconds). 0 = no successful run yet. */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Run")
	float BestRunTime = 0.f;

	/** Total enemies killed across all runs. */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Run")
	int32 TotalEnemiesKilled = 0;
};

// ============================================================================
// SaveGame wrapper for meta-progression
// ============================================================================

/**
 * Save game object for persisting roguelike meta-progression.
 * Each save slot stores a single FUWMetaProgression.
 */
UCLASS()
class UWGAMEPLAY_API UUWRunMetaSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "UW|Run")
	FUWMetaProgression MetaProgression;
};
