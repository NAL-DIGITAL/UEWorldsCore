// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWScoreTypes.generated.h"

class AUWPlayerState;

/** Team ID constants. Use int32 instead of enum for extensibility.
 *  0 = No team, 255 = Spectator, 1-254 = valid team IDs. */
namespace UWTeam
{
	inline constexpr int32 None = 0;
	inline constexpr int32 Spectator = 255;

	/** Convenience aliases for common 2/4 team setups */
	inline constexpr int32 Team1 = 1;
	inline constexpr int32 Team2 = 2;
	inline constexpr int32 Team3 = 3;
	inline constexpr int32 Team4 = 4;

	/** Is this a valid playable team? */
	inline bool IsValidTeam(int32 Id) { return Id > None && Id < Spectator; }
}

/**
 * Score event type
 * @deprecated Use FGameplayTag with UWTags::Score_* tags instead (e.g. UWTags::Score_Kill).
 */
UENUM(BlueprintType, meta = (DeprecatedNode, DeprecationMessage = "Use FGameplayTag EventType on FUWScoreEventData instead."))
enum class EUWScoreEvent : uint8
{
	Kill        UMETA(Hidden),
	Assist      UMETA(Hidden),
	Death       UMETA(Hidden),
	Suicide     UMETA(Hidden),
	Teamkill    UMETA(Hidden),
	Headshot    UMETA(Hidden),
	MultiKill   UMETA(Hidden),
	KillStreak  UMETA(Hidden),
	FirstBlood  UMETA(Hidden),
	ObjectiveCapture UMETA(Hidden),
	ObjectiveDefend  UMETA(Hidden),
	FlagCapture UMETA(Hidden),
	FlagReturn  UMETA(Hidden),
	Custom      UMETA(Hidden)
};

/**
 * Team identifier
 * @deprecated Use int32 TeamId with UWTeam:: constants instead.
 */
UENUM(BlueprintType, meta = (DeprecatedNode, DeprecationMessage = "Use int32 TeamId with UWTeam:: constants instead."))
enum class EUWTeamId : uint8
{
	None = 0      UMETA(Hidden),
	Team1 = 1     UMETA(Hidden),
	Team2 = 2     UMETA(Hidden),
	Team3 = 3     UMETA(Hidden),
	Team4 = 4     UMETA(Hidden),
	Spectator = 255 UMETA(Hidden)
};

/**
 * Score event data -- tag-driven, extensible.
 * EventType is a GameplayTag (UW.Score.Kill, UW.Score.Objective, etc.).
 * ContextTags carry additional detail (UW.Context.Kill.Headshot, etc.).
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWScoreEventData
{
	GENERATED_BODY()

	/** Event type tag (UW.Score.Kill, UW.Score.Assist, UW.Score.Death, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Score")
	FGameplayTag EventType;

	/** Points awarded/deducted */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Score")
	int32 Points = 0;

	/** Instigator player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Score")
	TWeakObjectPtr<APlayerState> Instigator;

	/** Victim player (if applicable) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Score")
	TWeakObjectPtr<APlayerState> Victim;

	/** Context tags -- additional qualifiers (UW.Context.Kill.Headshot, UW.Context.Kill.Teamkill, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Score")
	FGameplayTagContainer ContextTags;

	/** Additional multiplier (e.g., for combo) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Score")
	float Multiplier = 1.0f;

	/** Timestamp */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Score")
	float Timestamp = 0.0f;
};

/**
 * Player stats
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWPlayerStats
{
	GENERATED_BODY()

	/** Total score/points */
	UPROPERTY(BlueprintReadOnly)
	int32 Score = 0;

	/** Kills */
	UPROPERTY(BlueprintReadOnly)
	int32 Kills = 0;

	/** Deaths */
	UPROPERTY(BlueprintReadOnly)
	int32 Deaths = 0;

	/** Assists */
	UPROPERTY(BlueprintReadOnly)
	int32 Assists = 0;

	/** Suicides */
	UPROPERTY(BlueprintReadOnly)
	int32 Suicides = 0;

	/** Teamkills */
	UPROPERTY(BlueprintReadOnly)
	int32 Teamkills = 0;

	/** Headshots */
	UPROPERTY(BlueprintReadOnly)
	int32 Headshots = 0;

	/** Current kill streak */
	UPROPERTY(BlueprintReadOnly)
	int32 CurrentStreak = 0;

	/** Best kill streak */
	UPROPERTY(BlueprintReadOnly)
	int32 BestStreak = 0;

	/** Damage dealt */
	UPROPERTY(BlueprintReadOnly)
	float DamageDealt = 0.0f;

	/** Damage received */
	UPROPERTY(BlueprintReadOnly)
	float DamageReceived = 0.0f;

	/** Custom stats by tag (not replicated, local only) */
	TMap<FGameplayTag, int32> CustomStats;

	/** Get K/D ratio */
	float GetKDRatio() const { return Deaths > 0 ? static_cast<float>(Kills) / Deaths : static_cast<float>(Kills); }

	/** Reset stats */
	void Reset()
	{
		Score = 0;
		Kills = 0;
		Deaths = 0;
		Assists = 0;
		Suicides = 0;
		Teamkills = 0;
		Headshots = 0;
		CurrentStreak = 0;
		BestStreak = 0;
		DamageDealt = 0.0f;
		DamageReceived = 0.0f;
		CustomStats.Empty();
	}
};

/**
 * Team stats
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWTeamStats
{
	GENERATED_BODY()

	/** Team ID (0=None, 1-254=valid teams, 255=Spectator) */
	UPROPERTY(BlueprintReadOnly)
	int32 TeamId = UWTeam::None;

	/** Team score */
	UPROPERTY(BlueprintReadOnly)
	int32 Score = 0;

	/** Total kills */
	UPROPERTY(BlueprintReadOnly)
	int32 Kills = 0;

	/** Total deaths */
	UPROPERTY(BlueprintReadOnly)
	int32 Deaths = 0;

	/** Objectives captured */
	UPROPERTY(BlueprintReadOnly)
	int32 ObjectivesCaptured = 0;

	/** Round wins (for round-based modes) */
	UPROPERTY(BlueprintReadOnly)
	int32 RoundWins = 0;

	void Reset()
	{
		Score = 0;
		Kills = 0;
		Deaths = 0;
		ObjectivesCaptured = 0;
		RoundWins = 0;
	}
};

/**
 * Score configuration for game mode
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWScoreConfig
{
	GENERATED_BODY()

	/** Points per kill */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 KillPoints = 100;

	/** Points per assist */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 AssistPoints = 25;

	/** Points lost on death */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 DeathPenalty = 0;

	/** Points lost on suicide */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 SuicidePenalty = 50;

	/** Points lost on teamkill */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 TeamkillPenalty = 100;

	/** Headshot bonus */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 HeadshotBonus = 25;

	/** First blood bonus */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 FirstBloodBonus = 50;

	/** Multi-kill bonus (base, multiplied by count) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 MultiKillBonus = 25;

	/** Kill streak bonuses (streak count -> bonus points) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<int32, int32> StreakBonuses;

	/** Objective capture points */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 ObjectiveCapturePoints = 200;

	/** Objective defend points */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 ObjectiveDefendPoints = 100;

	/** Tag-based point overrides: maps EventType tag -> point value.
	 *  Checked before built-in point values for extensibility. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FGameplayTag, int32> TagPointOverrides;

	FUWScoreConfig()
	{
		// Default streak bonuses
		StreakBonuses.Add(5, 50);   // 5 kills = +50
		StreakBonuses.Add(10, 100); // 10 kills = +100
		StreakBonuses.Add(15, 150); // 15 kills = +150
		StreakBonuses.Add(20, 200); // 20 kills = +200
	}
};

/** Delegate for score changes */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWScoreChangedDelegate, APlayerState*, Player, int32, NewScore, int32, Delta);

/** Delegate for score events */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWScoreEventDelegate, const FUWScoreEventData&, EventData);

/** Delegate for kill events */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWKillDelegate, APlayerState*, Killer, APlayerState*, Victim, bool, bHeadshot);

/** Delegate for team score changes (now uses int32 TeamId) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWTeamScoreChangedDelegate, int32, TeamId, int32, NewScore, int32, Delta);
