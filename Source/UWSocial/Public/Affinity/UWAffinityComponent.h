// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Affinity/UWAffinityTypes.h"
#include "Core/UWAggregateTickSubsystem.h"
#include "UWAffinityComponent.generated.h"

class UUWAffinityComponent;

/** Fired when a player's affinity value changes (clamped, post-update). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FUWAffinityChangedDelegate,
	UUWAffinityComponent*, Component,
	AActor*, Player,
	int32, OldValue,
	int32, NewValue);

/** Fired when the player's resolved bracket changes (Stranger -> Friend, etc.). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FUWAffinityLevelChangedDelegate,
	UUWAffinityComponent*, Component,
	AActor*, Player,
	FName, OldLevelTag,
	FName, NewLevelTag);

/**
 * UWAffinityComponent — attached to an NPC actor.
 *
 * Tracks a relationship meter per (NPC, Player) pair, the bracket the meter
 * currently resolves to, and a rolling history of why the value changed.
 * Used by dialogue gates ("only the Lover branch unlocks at >= 80"), quest
 * rewards, gift-giving, and decay over time.
 *
 * Maps use TWeakObjectPtr<AActor> because a player Pawn can be destroyed/
 * respawned mid-session. Per project convention, weak pointers in TMaps are
 * NOT exposed as UPROPERTY — they are persisted via Save/Load helpers that
 * convert to FUWAffinitySaveEntry rows keyed by a stable string PlayerKey.
 */
UCLASS(ClassGroup = (UEWorlds), meta = (BlueprintSpawnableComponent))
class UWSOCIAL_API UUWAffinityComponent : public UActorComponent, public IUWAggregateTick
{
	GENERATED_BODY()

public:
	UUWAffinityComponent();

	// ========== Identity ==========

	/**
	 * Stable identifier for the NPC this component belongs to.
	 *
	 * This is the key gifts are looked up under (UUWGiftItem::NPCAffinityModifiers)
	 * and the key the save file is written against, so it must survive a respawn.
	 * Leave it unset and the owning actor's name is used, which is stable for
	 * placed actors but not for runtime-spawned ones — set it explicitly there.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity|Identity")
	FName NPCID;

	/** NPCID if set, otherwise the owning actor's name. Never NAME_None with a valid owner. */
	UFUNCTION(BlueprintPure, Category = "UW Affinity|Identity")
	FName GetNPCID() const;

	// ========== Configuration ==========

	/** Default upper bound for the affinity meter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity|Config")
	int32 DefaultMaxValue = 100;

	/** Default lower bound (negative for rivalries). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity|Config")
	int32 DefaultMinValue = 0;

	/** Starting value granted to a player on first interaction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity|Config")
	int32 InitialValue = 0;

	/** Kind of relationship modelled (affects designer intent, decay multipliers, etc.). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity|Config")
	EUWRelationshipKind RelationshipKind = EUWRelationshipKind::Platonic;

	/** Sorted bracket definitions (Stranger / Friend / Lover...). Filled in editor or via SetupDefaultLevels(). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity|Config")
	TArray<FUWAffinityLevel> AffinityLevels;

	/** Maximum number of history entries kept per player (older entries trimmed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity|Config", meta = (ClampMin = "1"))
	int32 MaxHistoryEntries = 32;

	/**
	 * Affinity points lost per second once a player has been away longer than
	 * DecayInactivityThreshold.
	 *
	 * Zero — the default — means the relationship never fades on its own, which
	 * is the behaviour every existing NPC had before decay was driven at all.
	 * Opt in per NPC; a relationship that decays without the designer asking
	 * for it is a bug, not a feature.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity|Decay", meta = (ClampMin = "0.0"))
	float DecayRatePerSecond = 0.0f;

	/** Seconds of no interaction before DecayRatePerSecond starts to apply. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity|Decay", meta = (ClampMin = "0.0"))
	float DecayInactivityThreshold = 60.0f;

	/** Populate AffinityLevels with the canonical Stranger/Acquaintance/.../Lover brackets. */
	UFUNCTION(BlueprintCallable, Category = "UW Affinity|Config")
	void SetupDefaultLevels();

	// ========== Per-Player Operations ==========

	/** Add affinity for a player (Delta may be negative to reduce). */
	UFUNCTION(BlueprintCallable, Category = "UW Affinity|Operations")
	void AddAffinity(AActor* Player, int32 Delta, FName ActionTag, FText Description);

	/** Convenience inverse of AddAffinity — subtracts |Delta|. */
	UFUNCTION(BlueprintCallable, Category = "UW Affinity|Operations")
	void RemoveAffinity(AActor* Player, int32 Delta, FName ActionTag, FText Description);

	/** Get the current affinity value for a player, or InitialValue if unseen. */
	UFUNCTION(BlueprintPure, Category = "UW Affinity|Query")
	int32 GetAffinity(AActor* Player) const;

	/** Get the bracket the player's value currently falls into. */
	UFUNCTION(BlueprintPure, Category = "UW Affinity|Query")
	FUWAffinityLevel GetAffinityLevel(AActor* Player) const;

	/** Get the interaction history for a player (most recent last). */
	UFUNCTION(BlueprintPure, Category = "UW Affinity|Query")
	TArray<FUWAffinityHistory> GetAffinityHistory(AActor* Player) const;

	/** Returns true if the player has reached (or surpassed) the bracket with the given tag. */
	UFUNCTION(BlueprintPure, Category = "UW Affinity|Query")
	bool HasReachedLevel(AActor* Player, FName LevelTag) const;

	/**
	 * Decay relationships for players who have not interacted recently.
	 * Each unit of DeltaTime drops affinity by DecayRate, scaled by InactivitySeconds.
	 * Call from an aggregate tick subsystem; no per-component Tick required.
	 *
	 * @param DeltaTime        Seconds since last decay update.
	 * @param DecayRate        Points lost per second of inactivity (typical: 0.001 - 0.05).
	 * @param InactivityThreshold  Seconds of inactivity before decay starts (default 60).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Affinity|Operations")
	void DecayInactivePlayers(float DeltaTime, float DecayRate, float InactivityThreshold = 60.0f);

	/** Reset a player's state (forget the meter and the history). */
	UFUNCTION(BlueprintCallable, Category = "UW Affinity|Operations")
	void ResetPlayer(AActor* Player);

	// ========== Save / Load ==========

	/** Serialise the per-player state into a portable array (for UWSaveGame). */
	UFUNCTION(BlueprintCallable, Category = "UW Affinity|Save")
	TArray<FUWAffinitySaveEntry> SaveState() const;

	/** Restore state from a save record. Existing in-memory state is replaced. */
	UFUNCTION(BlueprintCallable, Category = "UW Affinity|Save")
	void LoadState(const TArray<FUWAffinitySaveEntry>& Entries);

	// ========== Events ==========

	/** Fires every time a player's affinity value is mutated (after clamp). */
	UPROPERTY(BlueprintAssignable, Category = "UW Affinity|Events")
	FUWAffinityChangedDelegate OnAffinityChanged;

	/** Fires when the player crosses a bracket boundary. */
	UPROPERTY(BlueprintAssignable, Category = "UW Affinity|Events")
	FUWAffinityLevelChangedDelegate OnLevelChanged;

	// --- IUWAggregateTick ---

	/**
	 * Drives DecayInactivePlayers. Registered with UUWAggregateTickSubsystem in
	 * BeginPlay rather than ticking per component: a village of NPCs should cost
	 * one tick, not one tick each.
	 */
	virtual void AggregateTick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Resolve a stable key for a Player actor (PlayerState UniqueId string, or actor name fallback). */
	FString GetPlayerKey(AActor* Player) const;

	/** Convert a value to a level entry; returns an empty FUWAffinityLevel if none match. */
	FUWAffinityLevel ResolveLevel(int32 Value) const;

private:
	struct FAffinityRecord
	{
		int32 Value = 0;
		float LastInteractionTime = 0.0f;
		FName CachedLevelTag;
		TArray<FUWAffinityHistory> History;
	};

	/** Per-player affinity meter. Not UPROPERTY — weak pointer keys aren't UHT-friendly. */
	TMap<TWeakObjectPtr<AActor>, FAffinityRecord> Players;

	/** Persistent store keyed by stable string (PlayerState ID). Used when actor weak ptrs go stale. */
	TMap<FString, FAffinityRecord> PersistentByKey;

	/** Apply a delta to a record, write history, clamp, broadcast events. */
	void ApplyDelta(AActor* Player, int32 Delta, FName ActionTag, const FText& Description);
};
