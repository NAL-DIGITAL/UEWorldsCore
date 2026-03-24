// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWSpectatorTypes.generated.h"

/** Spectator camera viewing modes. */
UENUM(BlueprintType)
enum class EUWSpectatorMode : uint8
{
	/** Free-flying camera with full movement control. */
	FreeCam,
	/** Third-person camera following a target player. */
	FollowPlayer,
	/** First-person camera through the target player's eyes. */
	FirstPerson,
	/** Orbital camera rotating around a target player. */
	OrbitPlayer,
	/** Camera positioned at a fixed event viewpoint. */
	EventCam,
	/** Cinematic camera playing a predefined sequence. */
	Cinematic
};

/** Current state of the replay system. */
UENUM(BlueprintType)
enum class EUWReplayState : uint8
{
	/** No replay activity. */
	Idle,
	/** Actively recording gameplay. */
	Recording,
	/** Playing back a recorded replay. */
	Playing,
	/** Replay playback is paused. */
	Paused
};

/**
 * Configuration for spectator behavior per game mode.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWSpectatorSettings
{
	GENERATED_BODY()

	/** Free camera movement speed (units/sec). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Spectator|FreeCam", meta = (ClampMin = "100.0"))
	float FreeCamSpeed = 600.0f;

	/** Speed multiplier when sprinting in free cam. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Spectator|FreeCam", meta = (ClampMin = "1.0"))
	float FreeCamSprintMultiplier = 2.0f;

	/** Whether free camera mode is available to spectators. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Spectator|Permissions")
	bool bAllowFreeCam = true;

	/** Whether first-person spectating is available (game-mode dependent). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Spectator|Permissions")
	bool bAllowFirstPerson = true;

	/** Show floating player names above spectated players. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Spectator|HUD")
	bool bShowPlayerNames = true;

	/** Show health bars above spectated players. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Spectator|HUD")
	bool bShowHealthBars = true;

	/** Show kill feed while spectating. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Spectator|HUD")
	bool bShowKillFeed = true;

	/** Camera blend speed when transitioning between spectator modes or targets (higher = faster). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Spectator|Camera", meta = (ClampMin = "0.5", ClampMax = "20.0"))
	float CameraTransitionSpeed = 5.0f;

	/** Distance from target in orbit mode (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Spectator|Camera", meta = (ClampMin = "100.0"))
	float OrbitDistance = 400.0f;

	/** Height offset above target in orbit mode (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Spectator|Camera")
	float OrbitHeight = 200.0f;
};

/**
 * Configuration for the replay recording system.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWReplaySettings
{
	GENERATED_BODY()

	/** Automatically start recording when a match begins. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Spectator|Replay")
	bool bAutoRecord = false;

	/** Maximum recording duration in seconds. Recording stops automatically when exceeded. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Spectator|Replay", meta = (ClampMin = "30.0"))
	float MaxRecordDuration = 300.0f;

	/** Name for the replay file. If empty, a timestamped name is generated. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Spectator|Replay")
	FString ReplayName;
};

/**
 * Internal state tracked per spectating player controller.
 */
USTRUCT()
struct FUWSpectatorState
{
	GENERATED_BODY()

	/** Current spectator viewing mode. */
	UPROPERTY()
	EUWSpectatorMode Mode = EUWSpectatorMode::FreeCam;

	/** The player being followed/orbited (null in FreeCam). */
	UPROPERTY()
	TWeakObjectPtr<APlayerState> FollowTarget;

	/** Stored free-cam transform for returning after follow mode. */
	FTransform FreeCamTransform = FTransform::Identity;

	/** Whether this player is currently viewing a kill cam. */
	bool bInKillCam = false;

	/** Remaining duration for the active kill cam. */
	float KillCamTimer = 0.0f;

	/** The killer being shown during kill cam (to restore follow target after). */
	UPROPERTY()
	TWeakObjectPtr<APlayerState> KillCamKiller;

	/** The mode the spectator was in before kill cam started, so we can restore it. */
	EUWSpectatorMode PreKillCamMode = EUWSpectatorMode::FreeCam;

	/** The follow target before kill cam, so we can restore it. */
	UPROPERTY()
	TWeakObjectPtr<APlayerState> PreKillCamTarget;

	/** Current orbit angle in degrees (rotated each tick). */
	float OrbitAngle = 0.0f;
};
