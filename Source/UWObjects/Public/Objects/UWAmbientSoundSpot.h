// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWAmbientSoundSpot.generated.h"

class UAudioComponent;
class USoundAttenuation;

/**
 * UWAmbientSoundSpot - Positional 3D audio emitter.
 * Plays a sound attenuated by distance from the listener.
 * Can be toggled via the signal system.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWAmbientSoundSpot : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWAmbientSoundSpot();

	// ========== Components ==========

	/** Audio component for sound playback */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UAudioComponent> AudioComponent;

	// ========== Settings ==========

	/** Sound asset to play */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW AmbientSoundSpot|Settings")
	TObjectPtr<USoundBase> SoundAsset;

	/** Optional attenuation settings override */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW AmbientSoundSpot|Settings")
	TObjectPtr<USoundAttenuation> AttenuationSettings;

	/** Volume multiplier */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW AmbientSoundSpot|Settings", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float Volume = 1.0f;

	/** Whether to start playing automatically */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW AmbientSoundSpot|Settings")
	bool bAutoPlay = true;

	/** Whether to loop the sound */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW AmbientSoundSpot|Settings")
	bool bLoop = true;

	/** Pitch multiplier */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW AmbientSoundSpot|Settings", meta = (ClampMin = "0.1", ClampMax = "3.0"))
	float Pitch = 1.0f;

	// ========== State ==========

	/** Whether the sound is currently playing */
	UPROPERTY(BlueprintReadOnly, Category = "UW AmbientSoundSpot|State", ReplicatedUsing = OnRep_IsPlaying)
	bool bIsPlaying = false;

	/** Is the sound currently playing? */
	UFUNCTION(BlueprintPure, Category = "UW AmbientSoundSpot|State")
	bool IsPlaying() const { return bIsPlaying; }

	// ========== Control ==========

	/** Start playback */
	UFUNCTION(BlueprintCallable, Category = "UW AmbientSoundSpot|Control")
	void Play();

	/** Stop playback */
	UFUNCTION(BlueprintCallable, Category = "UW AmbientSoundSpot|Control")
	void Stop();

	/** Set volume */
	UFUNCTION(BlueprintCallable, Category = "UW AmbientSoundSpot|Control")
	void SetVolume(float NewVolume);

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW AmbientSoundSpot|Events", meta = (DisplayName = "On Sound Started"))
	void K2_OnSoundStarted();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW AmbientSoundSpot|Events", meta = (DisplayName = "On Sound Stopped"))
	void K2_OnSoundStopped();

	UFUNCTION()
	void OnRep_IsPlaying();

private:
	/** Configure audio component from settings */
	void ConfigureAudioComponent();
};
