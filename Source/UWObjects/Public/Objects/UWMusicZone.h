// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWZone.h"
#include "UWMusicZone.generated.h"

class UAudioComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWMusicZoneDelegate, AUWMusicZone*, Zone, AActor*, Actor);

/**
 * UWMusicZone - Volume-based ambient music with fade transitions.
 * Fades music in when a player enters, fades out on exit.
 * Supports priority to handle overlapping music zones.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWMusicZone : public AUWZone
{
	GENERATED_BODY()

public:
	AUWMusicZone();

	// ========== Components ==========

	/** Audio component for music playback */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UAudioComponent> MusicAudioComponent;

	// ========== Settings ==========

	/** Music track to play */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MusicZone|Settings")
	TObjectPtr<USoundBase> MusicAsset;

	/** Volume (0-1) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MusicZone|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Volume = 1.0f;

	/** Fade-in duration in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MusicZone|Settings", meta = (ClampMin = "0.0"))
	float FadeInTime = 2.0f;

	/** Fade-out duration in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MusicZone|Settings", meta = (ClampMin = "0.0"))
	float FadeOutTime = 3.0f;

	/** Whether to loop the music */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MusicZone|Settings")
	bool bLoop = true;

	/** Priority for overlapping zones (higher = takes precedence) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MusicZone|Settings")
	int32 Priority = 0;

	// ========== State ==========

	/** Number of players currently in the zone */
	UPROPERTY(BlueprintReadOnly, Category = "UW MusicZone|State")
	int32 PlayersInZone = 0;

	/** Is music currently playing? */
	UFUNCTION(BlueprintPure, Category = "UW MusicZone|State")
	bool IsMusicPlaying() const;

	// ========== Events ==========

	/** Called when music starts playing for an actor */
	UPROPERTY(BlueprintAssignable, Category = "UW MusicZone|Events")
	FUWMusicZoneDelegate OnMusicStarted;

	/** Called when music stops for an actor */
	UPROPERTY(BlueprintAssignable, Category = "UW MusicZone|Events")
	FUWMusicZoneDelegate OnMusicStopped;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW MusicZone|Events", meta = (DisplayName = "On Music Started"))
	void K2_OnMusicStarted(AActor* Actor);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW MusicZone|Events", meta = (DisplayName = "On Music Stopped"))
	void K2_OnMusicStopped(AActor* Actor);

private:
	/** Timer handle for delayed fade-out */
	FTimerHandle FadeOutTimerHandle;

	UFUNCTION()
	void HandleActorEntered(AUWZone* Zone, AActor* Actor);

	UFUNCTION()
	void HandleActorExited(AUWZone* Zone, AActor* Actor);

	/** Start music playback with fade-in */
	void StartMusic();

	/** Stop music playback with fade-out */
	void StopMusic();

	/** Check if the entering actor is a local player */
	bool IsLocalPlayer(AActor* Actor) const;
};
