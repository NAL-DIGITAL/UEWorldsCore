// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWReputationTypes.generated.h"

/** Reputation tier — determines NPC/faction behavior toward the player */
UENUM(BlueprintType)
enum class EUWReputationTier : uint8
{
	Hostile     UMETA(DisplayName = "Hostile"),      // -1000 .. -500
	Unfriendly  UMETA(DisplayName = "Unfriendly"),   // -500  .. -100
	Neutral     UMETA(DisplayName = "Neutral"),      // -100  .. 100
	Friendly    UMETA(DisplayName = "Friendly"),      // 100   .. 500
	Honored     UMETA(DisplayName = "Honored"),       // 500   .. 800
	Exalted     UMETA(DisplayName = "Exalted")        // 800   .. 1000
};

/** Static info about a reputation tier (threshold + display name) */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWReputationTierInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Reputation")
	EUWReputationTier Tier = EUWReputationTier::Neutral;

	/** Minimum reputation value for this tier (inclusive) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Reputation")
	float MinValue = -100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Reputation")
	FText DisplayName;
};

/**
 * How one faction relates to another.
 * When a player gains reputation with one faction, related factions are also affected.
 * Modifier range: -1.0 (full penalty) to +1.0 (full mirror gain).
 * Example: Guards +0.5 with Nobility means gaining 100 rep with Guards gives +50 Nobility.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWFactionRelationship
{
	GENERATED_BODY()

	/** The other faction affected by this relationship */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Reputation")
	FGameplayTag OtherFaction;

	/** Multiplier applied to reputation changes. -1..+1.
	 *  Positive = allied (rep spills over), Negative = rival (rep gain causes loss). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Reputation", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
	float Modifier = 0.f;
};

/**
 * Defines a single faction — its identity, default standing, and relationships.
 * Authored in a UUWFactionDatabase data asset.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWFactionDefinition
{
	GENERATED_BODY()

	/** Unique tag for this faction (e.g., UW.Faction.Guards) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Reputation")
	FGameplayTag FactionTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Reputation")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Reputation")
	FText Description;

	/** Starting reputation for new players (default 0 = Neutral) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Reputation", meta = (ClampMin = "-1000.0", ClampMax = "1000.0"))
	float InitialReputation = 0.f;

	/** How reputation changes with this faction propagate to others */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Reputation")
	TArray<FUWFactionRelationship> Relationships;
};

/**
 * A single reputation change event — stored in history for debugging / UI.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWReputationChange
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Reputation")
	FGameplayTag FactionTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Reputation")
	float Amount = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Reputation")
	FString Reason;

	/** World time when the change occurred */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Reputation")
	float Timestamp = 0.f;
};

/**
 * A single faction→reputation entry. Used instead of TMap for replication support.
 * UE does not support replicated TMaps, so we use a sorted TArray of these entries.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWFactionRepEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Reputation")
	FGameplayTag FactionTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Reputation")
	float Value = 0.f;

	bool operator==(const FUWFactionRepEntry& Other) const { return FactionTag == Other.FactionTag; }
};

/**
 * Helper: convert numeric reputation to tier.
 */
namespace UWReputation
{
	/** Absolute clamp bounds */
	constexpr float MinReputation = -1000.f;
	constexpr float MaxReputation = 1000.f;

	/** Tier thresholds (lower bound inclusive) */
	inline EUWReputationTier GetTierForValue(float Value)
	{
		if (Value >= 800.f) return EUWReputationTier::Exalted;
		if (Value >= 500.f) return EUWReputationTier::Honored;
		if (Value >= 100.f) return EUWReputationTier::Friendly;
		if (Value >= -100.f) return EUWReputationTier::Neutral;
		if (Value >= -500.f) return EUWReputationTier::Unfriendly;
		return EUWReputationTier::Hostile;
	}

	/** Human-readable name for a tier */
	inline FText GetTierDisplayName(EUWReputationTier Tier)
	{
		switch (Tier)
		{
		case EUWReputationTier::Hostile:    return NSLOCTEXT("UWReputation", "Hostile", "Hostile");
		case EUWReputationTier::Unfriendly: return NSLOCTEXT("UWReputation", "Unfriendly", "Unfriendly");
		case EUWReputationTier::Neutral:    return NSLOCTEXT("UWReputation", "Neutral", "Neutral");
		case EUWReputationTier::Friendly:   return NSLOCTEXT("UWReputation", "Friendly", "Friendly");
		case EUWReputationTier::Honored:    return NSLOCTEXT("UWReputation", "Honored", "Honored");
		case EUWReputationTier::Exalted:    return NSLOCTEXT("UWReputation", "Exalted", "Exalted");
		default: return FText::GetEmpty();
		}
	}

	/** Get all tier infos (sorted ascending) */
	inline TArray<FUWReputationTierInfo> GetAllTierInfos()
	{
		TArray<FUWReputationTierInfo> Infos;

		auto Add = [&](EUWReputationTier Tier, float Min)
		{
			FUWReputationTierInfo Info;
			Info.Tier = Tier;
			Info.MinValue = Min;
			Info.DisplayName = GetTierDisplayName(Tier);
			Infos.Add(Info);
		};

		Add(EUWReputationTier::Hostile,    -1000.f);
		Add(EUWReputationTier::Unfriendly, -500.f);
		Add(EUWReputationTier::Neutral,    -100.f);
		Add(EUWReputationTier::Friendly,    100.f);
		Add(EUWReputationTier::Honored,     500.f);
		Add(EUWReputationTier::Exalted,     800.f);

		return Infos;
	}

	/** Clamp a reputation value to valid range */
	inline float ClampReputation(float Value)
	{
		return FMath::Clamp(Value, MinReputation, MaxReputation);
	}
}
