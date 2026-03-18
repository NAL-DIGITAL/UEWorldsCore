// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Reputation/UWReputationTypes.h"
#include "UWFactionSubsystem.generated.h"

class UUWFactionDatabase;
class UUWReputationComponent;

/**
 * UUWFactionSubsystem — World-level subsystem that manages faction definitions
 * and orchestrates reputation changes with relationship cascading.
 *
 * Designers register a UUWFactionDatabase at world start (e.g., from a game mode).
 * This subsystem then provides:
 * - Faction info queries
 * - Relationship modifier lookups
 * - Cascading reputation changes (modify one faction → propagate to allies/rivals)
 */
UCLASS()
class UWPROGRESSION_API UUWFactionSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ===== Database Management =====

	/** Register a faction database. Overwrites any previously registered one. */
	UFUNCTION(BlueprintCallable, Category = "UW|Reputation")
	void RegisterFactionDatabase(UUWFactionDatabase* Database);

	/** Get the currently registered database (may be null) */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	UUWFactionDatabase* GetFactionDatabase() const { return ActiveDatabase; }

	/** Check if a database is loaded */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	bool HasFactionDatabase() const { return ActiveDatabase != nullptr; }

	// ===== Faction Queries =====

	/** Get the definition for a faction. Returns false if not found. */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	bool GetFactionInfo(const FGameplayTag& FactionTag, FUWFactionDefinition& OutDefinition) const;

	/** Get all registered faction tags */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	TArray<FGameplayTag> GetAllFactions() const;

	/** Get the relationship modifier between two factions (A's view of B).
	 *  Returns 0.0 if no relationship defined. */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	float GetFactionRelationshipModifier(const FGameplayTag& FactionA, const FGameplayTag& FactionB) const;

	/** Check if faction A is hostile toward faction B (modifier <= -0.3) */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	bool IsFactionHostileTo(const FGameplayTag& FactionA, const FGameplayTag& FactionB) const;

	/** Check if faction A is allied with faction B (modifier >= 0.3) */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	bool IsFactionAlliedWith(const FGameplayTag& FactionA, const FGameplayTag& FactionB) const;

	/** Get factions that are allied with the given faction */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	TArray<FGameplayTag> GetAlliedFactions(const FGameplayTag& FactionTag) const;

	/** Get factions that are hostile toward the given faction */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	TArray<FGameplayTag> GetHostileFactions(const FGameplayTag& FactionTag) const;

	// ===== Reputation Operations =====

	/** Apply a reputation change to a player's reputation component,
	 *  cascading to related factions via relationship modifiers.
	 *
	 *  @param ReputationComp  The player's reputation component
	 *  @param FactionTag      The primary faction being affected
	 *  @param Amount          Raw reputation change amount
	 *  @param Reason          Human-readable reason for the change
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Reputation")
	void ApplyReputationWithRelationships(UUWReputationComponent* ReputationComp,
		const FGameplayTag& FactionTag, float Amount, const FString& Reason);

	/** Get the display name for a faction tier based on a faction's reputation value */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	static FText GetTierDisplayName(EUWReputationTier Tier);

	/** Get all tier info objects */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	static TArray<FUWReputationTierInfo> GetAllTierInfos();

private:
	/** The active faction database */
	UPROPERTY()
	TObjectPtr<UUWFactionDatabase> ActiveDatabase;

	/** Cached lookup: FactionTag -> index into ActiveDatabase->Factions */
	TMap<FGameplayTag, int32> FactionIndexCache;

	/** Rebuild the faction index cache from ActiveDatabase */
	void RebuildCache();
};
