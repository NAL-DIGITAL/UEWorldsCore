// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Spectator/UWSpectatorTypes.h"
#include "UWSpectatorSubsystem.generated.h"

class APlayerController;
class APlayerState;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWSpectatorModeChanged, APlayerController*, Spectator, EUWSpectatorMode, OldMode, EUWSpectatorMode, NewMode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWFollowTargetChanged, APlayerController*, Spectator, APlayerState*, NewTarget);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWReplayStateChanged, EUWReplayState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWKillCamStarted, APlayerController*, Viewer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWKillCamEnded, APlayerController*, Viewer);

/**
 * UWSpectatorSubsystem - Manages spectator mode, player-following cameras, kill cams,
 * and the UE5 DemoNetDriver replay system.
 *
 * Spectator lifecycle:
 *  1. EnterSpectatorMode() — possesses SpectatorPawn, registers state
 *  2. SetSpectatorMode() / CycleNextPlayer() — switches camera behavior
 *  3. TriggerKillCam() — temporary override showing the killer's perspective
 *  4. ExitSpectatorMode() — restores original pawn
 *
 * Replay wraps UGameInstance::StartRecordingReplay / PlayReplay / StopRecordingReplay.
 */
UCLASS()
class UWGAMEPLAY_API UUWSpectatorSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	// ========== Lifecycle ==========

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	// ========== Player Management ==========

	/** Put a player controller into spectator mode with the given initial viewing mode. */
	UFUNCTION(BlueprintCallable, Category = "UW Spectator|Management")
	void EnterSpectatorMode(APlayerController* PC, EUWSpectatorMode InitialMode = EUWSpectatorMode::FreeCam);

	/** Remove a player from spectator mode and restore their original pawn. */
	UFUNCTION(BlueprintCallable, Category = "UW Spectator|Management")
	void ExitSpectatorMode(APlayerController* PC);

	/** Check whether a player controller is currently spectating. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Spectator|Management")
	bool IsSpectating(APlayerController* PC) const;

	/** Get all player controllers currently in spectator mode. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Spectator|Management")
	TArray<APlayerController*> GetSpectators() const;

	/** Get all alive (non-spectating) player states that can be followed. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Spectator|Management")
	TArray<APlayerState*> GetSpectatablePlayers() const;

	// ========== Camera Control ==========

	/** Switch the spectating player to a different viewing mode. */
	UFUNCTION(BlueprintCallable, Category = "UW Spectator|Camera")
	void SetSpectatorMode(APlayerController* PC, EUWSpectatorMode NewMode);

	/** Get the current spectator viewing mode for a player. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Spectator|Camera")
	EUWSpectatorMode GetCurrentMode(APlayerController* PC) const;

	/** Cycle to the next alive player as follow target. */
	UFUNCTION(BlueprintCallable, Category = "UW Spectator|Camera")
	void CycleNextPlayer(APlayerController* PC);

	/** Cycle to the previous alive player as follow target. */
	UFUNCTION(BlueprintCallable, Category = "UW Spectator|Camera")
	void CyclePrevPlayer(APlayerController* PC);

	/** Set a specific player as the follow target. */
	UFUNCTION(BlueprintCallable, Category = "UW Spectator|Camera")
	void SetFollowTarget(APlayerController* PC, APlayerState* Target);

	/** Get the player currently being followed by this spectator. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Spectator|Camera")
	APlayerState* GetFollowTarget(APlayerController* PC) const;

	// ========== Replay System ==========

	/** Start recording gameplay using UE5 DemoNetDriver. Returns true if recording started. */
	UFUNCTION(BlueprintCallable, Category = "UW Spectator|Replay")
	bool StartRecording(const FUWReplaySettings& Settings);

	/** Stop the current recording. Returns the replay filename. */
	UFUNCTION(BlueprintCallable, Category = "UW Spectator|Replay")
	FString StopRecording();

	/** Is the system currently recording? */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Spectator|Replay")
	bool IsRecording() const;

	/** Play back a previously recorded replay by name. */
	UFUNCTION(BlueprintCallable, Category = "UW Spectator|Replay")
	bool PlayReplay(const FString& ReplayName);

	/** Stop replay playback. */
	UFUNCTION(BlueprintCallable, Category = "UW Spectator|Replay")
	void StopReplay();

	/** Pause replay playback. */
	UFUNCTION(BlueprintCallable, Category = "UW Spectator|Replay")
	void PauseReplay();

	/** Resume replay playback after pausing. */
	UFUNCTION(BlueprintCallable, Category = "UW Spectator|Replay")
	void ResumeReplay();

	/** Set replay playback speed (0.25, 0.5, 1.0, 2.0, 4.0). */
	UFUNCTION(BlueprintCallable, Category = "UW Spectator|Replay")
	void SetReplaySpeed(float Speed);

	/** Get replay progress as a 0-1 fraction of total duration. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Spectator|Replay")
	float GetReplayProgress() const;

	/** Seek to a specific time (seconds) in the replay. */
	UFUNCTION(BlueprintCallable, Category = "UW Spectator|Replay")
	void SeekReplay(float TimeInSeconds);

	/** Get the current replay system state. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Spectator|Replay")
	EUWReplayState GetReplayState() const { return ReplayState; }

	// ========== Kill Cam ==========

	/** Trigger a kill cam: switches the victim's camera to follow the killer for the given duration,
	 *  then returns to the victim's previous spectator state. */
	UFUNCTION(BlueprintCallable, Category = "UW Spectator|KillCam")
	void TriggerKillCam(APlayerController* Victim, APlayerController* Killer, float Duration = 5.0f);

	// ========== Settings ==========

	/** Spectator configuration (editable at runtime). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Spectator|Settings")
	FUWSpectatorSettings SpectatorSettings;

	/** Replay configuration. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Spectator|Settings")
	FUWReplaySettings ReplaySettings;

	/** Get a const reference to the current spectator settings. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Spectator|Settings")
	const FUWSpectatorSettings& GetSettings() const { return SpectatorSettings; }

	// ========== Events ==========

	/** Broadcast when a spectator switches viewing mode. */
	UPROPERTY(BlueprintAssignable, Category = "UW Spectator|Events")
	FUWSpectatorModeChanged OnSpectatorModeChanged;

	/** Broadcast when a spectator starts following a different player. */
	UPROPERTY(BlueprintAssignable, Category = "UW Spectator|Events")
	FUWFollowTargetChanged OnFollowTargetChanged;

	/** Broadcast when the replay system changes state. */
	UPROPERTY(BlueprintAssignable, Category = "UW Spectator|Events")
	FUWReplayStateChanged OnReplayStateChanged;

	/** Broadcast when a kill cam starts for a viewer. */
	UPROPERTY(BlueprintAssignable, Category = "UW Spectator|Events")
	FUWKillCamStarted OnKillCamStarted;

	/** Broadcast when a kill cam ends for a viewer. */
	UPROPERTY(BlueprintAssignable, Category = "UW Spectator|Events")
	FUWKillCamEnded OnKillCamEnded;

protected:
	/** Per-controller spectator state. */
	UPROPERTY()
	TMap<TObjectPtr<APlayerController>, FUWSpectatorState> SpectatorData;

	/** Replay system state. */
	EUWReplayState ReplayState = EUWReplayState::Idle;

	/** Name of the replay currently being recorded. */
	FString ActiveReplayName;

	/** Timer tracking how long we've been recording (for MaxRecordDuration). */
	float RecordingElapsed = 0.0f;

	/** Current replay playback speed. */
	float CurrentReplaySpeed = 1.0f;

	/** Cached pawns so we can restore them when exiting spectator mode. */
	UPROPERTY()
	TMap<TObjectPtr<APlayerController>, TWeakObjectPtr<APawn>> CachedPawns;

	// ========== Internal ==========

	/** Tick kill cam timers and end kill cams that have expired. */
	void TickKillCams(float DeltaTime);

	/** Tick follow/orbit camera updates for all spectators. */
	void TickSpectatorCameras(float DeltaTime);

	/** Tick recording duration tracking. */
	void TickRecording(float DeltaTime);

	/** Apply camera positioning for a single spectator based on their current mode. */
	void UpdateSpectatorCamera(APlayerController* PC, FUWSpectatorState& State, float DeltaTime);

	/** Set replay state and broadcast delegate. */
	void SetReplayState(EUWReplayState NewState);

	/** Build a list of alive player states suitable as follow targets. */
	TArray<APlayerState*> BuildSpectatableList() const;

	/** Cycle follow target by offset (+1 = next, -1 = prev). */
	void CycleTarget(APlayerController* PC, int32 Direction);

	/** Generate a unique replay filename from the current timestamp. */
	FString GenerateReplayName() const;

	/** End a kill cam for a specific controller, restoring prior state. */
	void EndKillCam(APlayerController* PC, FUWSpectatorState& State);
};
