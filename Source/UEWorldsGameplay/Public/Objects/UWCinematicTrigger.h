// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWCinematicTrigger.generated.h"

class AUWCharacter;
class ULevelSequence;
class ULevelSequencePlayer;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWCinematicFinished, AUWCinematicTrigger*, Trigger);

/**
 * UWCinematicTrigger - Plays a LevelSequence cinematic.
 * Supports input locking, camera override, and networked multicast playback.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWCinematicTrigger : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWCinematicTrigger();

	// ========== Cinematic Settings ==========

	/** Level sequence to play */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Cinematic|Settings")
	TSoftObjectPtr<ULevelSequence> SequenceAsset;

	/** If true, locks player input during playback */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Cinematic|Settings")
	bool bLockInput = true;

	/** If true, overrides the camera to the sequence's camera */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Cinematic|Settings")
	bool bOverrideCamera = true;

	/** If true, playback is multicast to all clients */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Cinematic|Settings")
	bool bMulticastPlayback = true;

	// ========== Events ==========

	/** Called when the cinematic finishes playing */
	UPROPERTY(BlueprintAssignable, Category = "UW Cinematic|Events")
	FUWCinematicFinished OnCinematicFinished;

	// ========== Control ==========

	/** Play the cinematic sequence */
	UFUNCTION(BlueprintCallable, Category = "UW Cinematic|Control")
	void PlayCinematic(AUWCharacter* TriggeringPlayer);

	/** Stop the cinematic sequence */
	UFUNCTION(BlueprintCallable, Category = "UW Cinematic|Control")
	void StopCinematic();

	/** Is a cinematic currently playing? */
	UFUNCTION(BlueprintPure, Category = "UW Cinematic|State")
	bool IsPlaying() const { return bIsPlaying; }

protected:
	/** The active sequence player */
	UPROPERTY()
	TObjectPtr<ULevelSequencePlayer> SequencePlayer;

	/** Blueprint event for cinematic started */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Cinematic|Events", meta = (DisplayName = "On Cinematic Started"))
	void K2_OnCinematicStarted(AUWCharacter* TriggeringPlayer);

	/** Blueprint event for cinematic finished */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Cinematic|Events", meta = (DisplayName = "On Cinematic Finished"))
	void K2_OnCinematicFinished();

	/** Multicast RPC to play cinematic on all clients */
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_PlayCinematic();

private:
	/** Is a cinematic currently playing */
	bool bIsPlaying = false;

	/** Player that triggered the cinematic */
	TWeakObjectPtr<AUWCharacter> TriggeringPlayerRef;

	/** Called when the sequence finishes */
	UFUNCTION()
	void OnSequenceFinished();

	/** Create and configure the sequence player */
	bool CreateSequencePlayer();

	/** Lock/unlock input on the triggering player */
	void SetInputLocked(bool bLocked);
};
