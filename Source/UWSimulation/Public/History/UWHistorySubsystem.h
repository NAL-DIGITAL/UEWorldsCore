// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWHistorySubsystem — DF-inspired pre-play history generator.
//
// At world init (or explicit BP/Lua call) simulates N years of monthly ticks
// over a small in-memory faction reputation + population model.  Each month
// probabilistic spawners (war, plague, hero, ...) may record a
// FUWHistoricalEvent, mutating the in-sim faction state for downstream
// causality.  The resulting event log is the "backstory" that NPCs, AI Editor
// prompts, and quest generators can mine.
//
// MVP scope (Sprint 3, 2026-06-02):
//   - 50 years, ~5 factions, top-N aggregation by month tick.
//   - Three event spawners: War / Plague / Hero (Famine + Migration tags
//     defined for forward compatibility).
//   - JSON save/load via FJsonObjectConverter.
//   - No replication: history is generated server-side once and either
//     persisted or recomputed deterministically from (Seed, Years).
//
// Tags live in UWSimulation/Public/UWSimulationTags.h.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "Math/RandomStream.h"
#include "History/UWHistoryTypes.h"
#include "UWHistorySubsystem.generated.h"

UCLASS(BlueprintType)
class UWSIMULATION_API UUWHistorySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// ── USubsystem ───────────────────────────────────────────────────
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Convenience accessor from any object with a world context. */
	UFUNCTION(BlueprintPure, Category = "UW|History", meta = (WorldContext = "WorldContextObject"))
	static UUWHistorySubsystem* Get(const UObject* WorldContextObject);

	// ── Generation ───────────────────────────────────────────────────

	/** Generate N years of history starting from seed. Returns event count. */
	UFUNCTION(BlueprintCallable, Category = "UW|History")
	int32 GenerateHistory(int32 Years, int32 Seed);

	// ── Query API ────────────────────────────────────────────────────

	/** Get all generated events. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|History")
	const TArray<FUWHistoricalEvent>& GetAllEvents() const { return Events; }

	/**
	 * Get events whose EventTag matches ANY tag in the supplied container
	 * (parent-aware match via MatchesAny).
	 */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|History")
	void QueryEvents(FGameplayTagContainer Tags, TArray<FUWHistoricalEvent>& OutEvents) const;

	/** Get events involving a specific faction (primary or secondary). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|History")
	void GetFactionEvents(FGameplayTag FactionTag, TArray<FUWHistoricalEvent>& OutEvents) const;

	/** Last-used seed (for reproducibility / save metadata). */
	UFUNCTION(BlueprintPure, Category = "UW|History")
	int32 GetLastSeed() const { return LastSeed; }

	/** Last-used year count. */
	UFUNCTION(BlueprintPure, Category = "UW|History")
	int32 GetLastYears() const { return LastYears; }

	// ── Persistence ──────────────────────────────────────────────────

	/**
	 * Serialise Events to JSON at FilePath. If FilePath is relative, it is
	 * resolved under <ProjectSaved>/History/. Returns true on success.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|History")
	bool SaveToJson(const FString& FilePath) const;

	/** Load Events from JSON at FilePath (same path resolution rules as Save). */
	UFUNCTION(BlueprintCallable, Category = "UW|History")
	bool LoadFromJson(const FString& FilePath);

	// ── Tuning ───────────────────────────────────────────────────────

	/** Auto-generate on init if true. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|History")
	bool bAutoGenerate = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|History")
	int32 DefaultYears = 50;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|History")
	int32 DefaultSeed = 12345;

	/** Configurable factions to simulate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|History")
	TArray<FGameplayTag> SimulatedFactions;

protected:
	// ── Tick pipeline ────────────────────────────────────────────────

	/** Run one game-month tick. */
	void TickMonth(int32 Year, int32 Month, FRandomStream& Rand);

	/** Try to spawn a War event between two factions with low rep. */
	void TrySpawnWar(int32 Year, int32 Month, FRandomStream& Rand);

	/** Try to spawn a Plague event hitting one faction. */
	void TrySpawnPlague(int32 Year, int32 Month, FRandomStream& Rand);

	/** Try to spawn a Hero event creating a named individual. */
	void TrySpawnHero(int32 Year, int32 Month, FRandomStream& Rand);

	/** Generate a procedural name for an event. */
	FString GenerateEventName(FGameplayTag EventType, FGameplayTag PrimaryFaction, FRandomStream& Rand) const;

	/** Apply event consequences to the in-memory faction matrix. */
	void ApplyEventEffects(const FUWHistoricalEvent& Evt);

	/** Resolve a possibly-relative path under <ProjectSaved>/History/. */
	FString ResolveHistoryPath(const FString& FilePath) const;

private:
	UPROPERTY()
	TArray<FUWHistoricalEvent> Events;

	/** Internal in-memory faction reputation matrix for the sim. */
	TMap<TPair<FGameplayTag, FGameplayTag>, int32> SimReputation;

	/** Faction population (used for plague spread + war casualties). */
	TMap<FGameplayTag, float> SimPopulation;

	/** Cached seed/years from the last GenerateHistory call. */
	int32 LastSeed = 0;
	int32 LastYears = 0;
};
