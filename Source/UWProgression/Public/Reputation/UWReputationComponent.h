// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Reputation/UWReputationTypes.h"
#include "UWReputationComponent.generated.h"

class UUWFactionSubsystem;

// Fired whenever a faction's reputation value changes
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FUWOnReputationChanged,
	FGameplayTag, FactionTag, float, NewValue, float, OldValue, const FString&, Reason);

// Fired when reputation crosses a tier boundary
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWOnReputationTierChanged,
	FGameplayTag, FactionTag, EUWReputationTier, NewTier, EUWReputationTier, OldTier);

/**
 * UUWReputationComponent — Tracks a player's standing with every faction.
 *
 * Attached to player pawns/controllers. Stores per-faction reputation as floats,
 * fires delegates on value changes and tier transitions, and integrates with
 * UUWFactionSubsystem for relationship cascading.
 *
 * Supports:
 * - Replicated reputation state for multiplayer
 * - Save/Load via UWSaveable-style serialization
 * - Tier queries for gating (shops, quests, dialogue)
 * - Full history of reputation changes
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWPROGRESSION_API UUWReputationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWReputationComponent();

	// ========== Configuration ==========

	/** Maximum number of history entries to keep per player (0 = unlimited) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Reputation", meta = (ClampMin = "0"))
	int32 MaxHistorySize = 200;

	// ========== Queries ==========

	/** Get current reputation value for a faction. Returns 0.0 if not tracked. */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	float GetReputation(const FGameplayTag& FactionTag) const;

	/** Get the current tier for a faction */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	EUWReputationTier GetTier(const FGameplayTag& FactionTag) const;

	/** Check if player meets a minimum reputation tier for a faction */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	bool MeetsReputationRequirement(const FGameplayTag& FactionTag, EUWReputationTier MinTier) const;

	/** Check if player meets a minimum reputation value for a faction */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	bool MeetsReputationValueRequirement(const FGameplayTag& FactionTag, float MinValue) const;

	/** Get all faction tags this component currently tracks */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	TArray<FGameplayTag> GetTrackedFactions() const;

	/** Get the reputation change history */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	TArray<FUWReputationChange> GetHistory() const { return History; }

	/** Get the history filtered to a specific faction */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	TArray<FUWReputationChange> GetHistoryForFaction(const FGameplayTag& FactionTag) const;

	/** Get all current reputations as an array */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	const TArray<FUWFactionRepEntry>& GetAllReputations() const { return Reputations; }

	// ========== Actions ==========

	/** Modify reputation for a single faction. Does NOT cascade to related factions.
	 *  Use UUWFactionSubsystem::ApplyReputationWithRelationships for cascading. */
	UFUNCTION(BlueprintCallable, Category = "UW|Reputation")
	void ModifyReputation(const FGameplayTag& FactionTag, float Amount, const FString& Reason);

	/** Set reputation for a faction directly (no cascade, no history entry). */
	UFUNCTION(BlueprintCallable, Category = "UW|Reputation")
	void SetReputation(const FGameplayTag& FactionTag, float Value);

	/** Initialize reputations from a faction database (sets initial values for all factions) */
	UFUNCTION(BlueprintCallable, Category = "UW|Reputation")
	void InitializeFromDatabase(const class UUWFactionDatabase* Database);

	/** Clear all reputation data and history */
	UFUNCTION(BlueprintCallable, Category = "UW|Reputation")
	void ResetAllReputations();

	// ========== Events ==========

	/** Broadcast when any faction's reputation value changes */
	UPROPERTY(BlueprintAssignable, Category = "UW|Reputation")
	FUWOnReputationChanged OnReputationChanged;

	/** Broadcast when reputation crosses a tier boundary */
	UPROPERTY(BlueprintAssignable, Category = "UW|Reputation")
	FUWOnReputationTierChanged OnTierChanged;

	/** Blueprint-implementable event for tier changes */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|Reputation", meta = (DisplayName = "On Tier Changed"))
	void K2_OnTierChanged(FGameplayTag FactionTag, EUWReputationTier NewTier, EUWReputationTier OldTier);

	// ========== Serialization ==========

	/** Serialize reputation data to a JSON object for save games */
	void SerializeToJson(TSharedRef<FJsonObject> OutJson) const;

	/** Deserialize reputation data from a JSON object (save game load) */
	void DeserializeFromJson(const TSharedRef<FJsonObject>& InJson);

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	/** Per-faction reputation values. Uses TArray (not TMap) because UE does not support replicated TMaps. */
	UPROPERTY(ReplicatedUsing = OnRep_Reputations)
	TArray<FUWFactionRepEntry> Reputations;

	/** History of reputation changes (most recent first) */
	UPROPERTY()
	TArray<FUWReputationChange> History;

	/** Cached tier per faction — used to detect tier transitions */
	TMap<FGameplayTag, EUWReputationTier> CachedTiers;

	UFUNCTION()
	void OnRep_Reputations();

	/** Check for tier transitions after a reputation value change */
	void CheckTierTransition(const FGameplayTag& FactionTag, float OldValue, float NewValue);

	/** Record a history entry and trim if needed */
	void AddHistoryEntry(const FGameplayTag& FactionTag, float Amount, const FString& Reason);
};
