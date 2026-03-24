// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWWorldEventTypes.generated.h"

// ========== Enums ==========

/** State machine for a live world event. */
UENUM(BlueprintType)
enum class EUWWorldEventState : uint8
{
	/** Registered but not yet triggered. */
	Pending,
	/** Announcement phase — players can see it on the map / HUD but it hasn't started. */
	Announced,
	/** Event is live — objectives active, spawns happening. */
	Active,
	/** All objectives met, playing completion sequence (VFX/VO). */
	Completing,
	/** Finished successfully — rewards distributed. */
	Completed,
	/** Failed — time ran out or players abandoned. */
	Failed
};

/** Gameplay archetype of the world event. */
UENUM(BlueprintType)
enum class EUWWorldEventCategory : uint8
{
	/** Single powerful boss enemy. */
	WorldBoss,
	/** Multi-objective public quest (GW2 / FFXIV style). */
	PublicQuest,
	/** Waves of enemies invade an area. */
	Invasion,
	/** Escort an NPC / vehicle along a path. */
	Escort,
	/** Defend a location from attackers. */
	Defense,
	/** Collaborative resource gathering. */
	Gathering,
	/** Cooperative puzzle requiring multiple players. */
	Puzzle,
	/** Multi-phase raid encounter for large groups. */
	RaidBoss
};

// ========== Structs ==========

/** A single trackable objective within a world event. */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWWorldEventObjective
{
	GENERATED_BODY()

	/** Unique identifier within the event. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Objective")
	FName ObjectiveID;

	/** Player-facing description. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Objective")
	FText Description;

	/** How many units to reach (kills, items collected, etc.). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Objective", meta = (ClampMin = "1"))
	int32 TargetCount = 1;

	/** Shared live count across all participants. */
	UPROPERTY(BlueprintReadWrite, Category = "UW World Events|Objective")
	int32 CurrentCount = 0;

	/** If true, failing this objective does not fail the event. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Objective")
	bool bIsOptional = false;

	/** Gameplay tag granted as a bonus reward when this objective is completed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Objective")
	FGameplayTag BonusRewardTag;

	/** Returns true when CurrentCount >= TargetCount. */
	bool IsComplete() const { return CurrentCount >= TargetCount; }

	/** Returns progress ratio clamped to 0..1. */
	float GetProgressPercent() const
	{
		if (TargetCount <= 0) return 1.0f;
		return FMath::Clamp(static_cast<float>(CurrentCount) / static_cast<float>(TargetCount), 0.0f, 1.0f);
	}
};

/** Reward payload distributed when an event ends successfully. */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWWorldEventReward
{
	GENERATED_BODY()

	/** Experience points awarded. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Reward", meta = (ClampMin = "0"))
	int32 XP = 0;

	/** Economy currency to grant. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Reward")
	FName CurrencyID;

	/** Amount of the currency. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Reward", meta = (ClampMin = "0"))
	int32 CurrencyAmount = 0;

	/** Item IDs to grant (looked up via inventory system). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Reward")
	TArray<FName> ItemRewards;

	/** If true, players with higher contribution get proportionally better rewards. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Reward")
	bool bScaleWithContribution = true;
};

/** Static definition of a world event — authored in data or at runtime. */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWWorldEventDefinition
{
	GENERATED_BODY()

	/** Unique event identifier (e.g. "AncientDragon_01"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Definition")
	FName EventID;

	/** Player-facing name. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Definition")
	FText EventName;

	/** Player-facing description. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Definition")
	FText Description;

	/** Gameplay archetype. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Definition")
	EUWWorldEventCategory EventType = EUWWorldEventCategory::PublicQuest;

	/** Maximum time in seconds before the event auto-fails. 0 = unlimited. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Definition", meta = (ClampMin = "0.0"))
	float Duration = 0.0f;

	/** Minimum players required to start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Definition", meta = (ClampMin = "1"))
	int32 MinPlayers = 1;

	/** Maximum concurrent participants. 0 = unlimited. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Definition", meta = (ClampMin = "0"))
	int32 MaxPlayers = 0;

	/** Ordered list of objectives. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Definition")
	TArray<FUWWorldEventObjective> Objectives;

	/** Reward handed out on success. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Definition")
	FUWWorldEventReward Rewards;

	/** Actor class spawned for WorldBoss / RaidBoss events. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Definition")
	TSubclassOf<AActor> BossClass;

	/** Enemy classes spawned for Invasion / Defense events. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Definition")
	TArray<TSubclassOf<AActor>> SpawnClasses;

	/** World-space center of the event. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Definition")
	FVector EventLocation = FVector::ZeroVector;

	/** Participation radius around EventLocation (UE units). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Definition", meta = (ClampMin = "0.0"))
	float EventRadius = 5000.0f;

	/** Seconds to display the announcement before starting. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Definition", meta = (ClampMin = "0.0"))
	float AnnounceTime = 30.0f;

	/** Cooldown before this event can trigger again (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Definition", meta = (ClampMin = "0.0"))
	float CooldownTime = 300.0f;

	/** Difficulty multiplier applied per extra participant beyond MinPlayers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Definition", meta = (ClampMin = "0.0"))
	float DifficultyScaling = 0.1f;

	/** If true the event starts automatically via scheduling; otherwise requires a trigger. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Definition")
	bool bAutoStart = false;
};

/** Per-player contribution tracking for a live event. */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWPlayerContribution
{
	GENERATED_BODY()

	/** Net-unique player identifier (usually APlayerState::GetUniqueId().ToString()). */
	UPROPERTY(BlueprintReadWrite, Category = "UW World Events|Contribution")
	FString PlayerID;

	/** Cached player display name. */
	UPROPERTY(BlueprintReadWrite, Category = "UW World Events|Contribution")
	FString PlayerName;

	/** Total damage dealt to event actors. */
	UPROPERTY(BlueprintReadWrite, Category = "UW World Events|Contribution")
	float DamageDealt = 0.0f;

	/** Number of objectives this player personally advanced. */
	UPROPERTY(BlueprintReadWrite, Category = "UW World Events|Contribution")
	int32 ObjectivesCompleted = 0;

	/** Seconds spent inside the event radius. */
	UPROPERTY(BlueprintReadWrite, Category = "UW World Events|Contribution")
	float TimeParticipated = 0.0f;

	/** Computed weighted score (damage * 1.0 + objectives * 100 + time * 0.5). */
	UPROPERTY(BlueprintReadWrite, Category = "UW World Events|Contribution")
	float ContributionScore = 0.0f;

	/** Recompute ContributionScore from the raw values. */
	void RecalculateScore()
	{
		ContributionScore = DamageDealt * 1.0f
			+ static_cast<float>(ObjectivesCompleted) * 100.0f
			+ TimeParticipated * 0.5f;
	}
};

/** Full runtime state for a single active world event. */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWActiveWorldEvent
{
	GENERATED_BODY()

	/** Immutable definition copied at start. */
	UPROPERTY(BlueprintReadOnly, Category = "UW World Events|Active")
	FUWWorldEventDefinition Definition;

	/** Current state machine position. */
	UPROPERTY(BlueprintReadOnly, Category = "UW World Events|Active")
	EUWWorldEventState State = EUWWorldEventState::Pending;

	/** Server world-time when the event entered Active state. */
	UPROPERTY(BlueprintReadOnly, Category = "UW World Events|Active")
	float StartTime = 0.0f;

	/** Seconds elapsed since entering Active state. */
	UPROPERTY(BlueprintReadOnly, Category = "UW World Events|Active")
	float ElapsedTime = 0.0f;

	/** Per-player tracking. */
	UPROPERTY(BlueprintReadOnly, Category = "UW World Events|Active")
	TArray<FUWPlayerContribution> Participants;

	/** Actors spawned by the event (boss, minions, props). Weak to tolerate external destruction. */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> SpawnedActors;

	/** Live objective progress — copied from Definition at start, updated in-place. */
	UPROPERTY(BlueprintReadOnly, Category = "UW World Events|Active")
	TArray<FUWWorldEventObjective> CurrentObjectives;

	/** Find a participant by PlayerID. Returns nullptr if not found. */
	FUWPlayerContribution* FindParticipant(const FString& InPlayerID)
	{
		return Participants.FindByPredicate([&](const FUWPlayerContribution& P)
		{
			return P.PlayerID == InPlayerID;
		});
	}

	/** Returns true when all required (non-optional) objectives are complete. */
	bool AreRequiredObjectivesComplete() const
	{
		for (const FUWWorldEventObjective& Obj : CurrentObjectives)
		{
			if (!Obj.bIsOptional && !Obj.IsComplete())
			{
				return false;
			}
		}
		return true;
	}

	/** Get current difficulty multiplier based on participant count and DifficultyScaling. */
	float GetDifficultyMultiplier() const
	{
		const int32 ExtraPlayers = FMath::Max(0, Participants.Num() - Definition.MinPlayers);
		return 1.0f + static_cast<float>(ExtraPlayers) * Definition.DifficultyScaling;
	}
};
