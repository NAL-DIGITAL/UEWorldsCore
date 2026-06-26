// Copyright NALWorlds Team. All Rights Reserved.
//
// UWHistoryTypes.h
//
// Data types used by the UUWHistorySubsystem to record aggregated pre-play
// world history (~50 years of monthly ticks compressed to top-N events).
//
// Sprint 3 (2026-06-02): MVP scope. See
//   docs/architecture/universal-simulation-architecture.md
// and the Sprint 3 spec for context.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWHistoryTypes.generated.h"

// =============================================================================
// FUWHistoricalEvent — a single recorded incident in the generated backstory.
//   Severity scale: 0 = minor, 1 = major, 2 = catastrophic.
// =============================================================================
USTRUCT(BlueprintType)
struct UWSIMULATION_API FUWHistoricalEvent
{
	GENERATED_BODY()

	/** Game year this happened (0..N). */
	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "History")
	int32 Year = 0;

	/** Month 0..11. */
	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "History")
	int32 Month = 0;

	/** Event type — UW.Event.History.War, UW.Event.History.Plague, etc. */
	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "History")
	FGameplayTag EventTag;

	/** Faction(s) involved (max 2 for clarity). */
	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "History")
	FGameplayTag PrimaryFaction;

	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "History")
	FGameplayTag SecondaryFaction;

	/** Severity / scale (0=minor, 1=major, 2=catastrophic). */
	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "History")
	int32 Severity = 0;

	/** Generated descriptive name (e.g., "The Iron Plague", "War of the Crimson Throne"). */
	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "History")
	FString Name;

	/** Optional named NPCs. */
	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "History")
	TArray<FString> NamedActors;
};

// =============================================================================
// FUWHistoricalEra — a window of consecutive years grouped under a label.
//   Reserved for future post-processing (era detection); the MVP subsystem
//   does not auto-populate this, but exposes the type so save files can
//   evolve forward-compatibly.
// =============================================================================
USTRUCT(BlueprintType)
struct UWSIMULATION_API FUWHistoricalEra
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "History")
	int32 StartYear = 0;

	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "History")
	int32 EndYear = 0;

	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "History")
	FString EraName;

	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "History")
	TArray<FUWHistoricalEvent> Events;
};

// =============================================================================
// FUWHistorySaveData — top-level wrapper persisted to JSON by SaveToJson /
//   LoadFromJson.  Wrapping the Events array in a struct keeps the on-disk
//   format an object (which is forward-compatible) rather than a bare array.
// =============================================================================
USTRUCT(BlueprintType)
struct UWSIMULATION_API FUWHistorySaveData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "History")
	int32 FormatVersion = 1;

	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "History")
	int32 Seed = 0;

	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "History")
	int32 Years = 0;

	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "History")
	TArray<FUWHistoricalEvent> Events;

	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "History")
	TArray<FUWHistoricalEra> Eras;
};
