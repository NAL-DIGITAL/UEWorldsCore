// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWAudioAnalyzer.generated.h"

class UAudioComponent;

/**
 * Audio channel enum for selecting which frequency band to react to.
 */
UENUM(BlueprintType)
enum class EUWAudioChannel : uint8
{
	Bass,
	Mid,
	High,
	Beat,
	Amplitude
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWAudioAnalyzerBeatDelegate, float, BeatIntensity);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWAudioAnalyzerLevelDelegate, EUWAudioChannel, Channel, float, Level);

/**
 * UWAudioAnalyzer - Audio analysis primitive that drives the signal system.
 *
 * Plays audio through a UAudioComponent and performs real-time amplitude
 * analysis with frequency band estimation and beat detection. Sends signals
 * to all connected primitives on beats, bass/high thresholds, and amplitude
 * changes — enabling any primitive to react to music without code changes.
 *
 * Analysis approach: envelope follower on amplitude with BPM-based beat
 * prediction when BPM is known, or peak-detection when BPM is zero.
 * Frequency bands are estimated using a low-pass envelope model weighted
 * by the amplitude, with manual frequency range overrides.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWAudioAnalyzer : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWAudioAnalyzer();

	// ========== Components ==========

	/** Audio component for playback and analysis */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UAudioComponent> AudioComponent;

	// ========== Settings ==========

	/** The sound to analyze */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Settings")
	TObjectPtr<USoundBase> AudioSource;

	/** Sensitivity for beat detection (0-1). Lower = more sensitive. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BeatThreshold = 0.6f;

	/** Frequency range for bass analysis (Hz) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Settings")
	FVector2D BassFrequencyRange = FVector2D(20.0f, 250.0f);

	/** Frequency range for mid analysis (Hz) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Settings")
	FVector2D MidFrequencyRange = FVector2D(250.0f, 4000.0f);

	/** Frequency range for high analysis (Hz) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Settings")
	FVector2D HighFrequencyRange = FVector2D(4000.0f, 20000.0f);

	/** How many times per second to run analysis (controls signal rate) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Settings", meta = (ClampMin = "1.0", ClampMax = "120.0"))
	float AnalysisRate = 30.0f;

	/** Known BPM for beat prediction. 0 = auto-detect from peaks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Settings", meta = (ClampMin = "0.0", ClampMax = "300.0"))
	float BPM = 0.0f;

	/** Whether to start playing on BeginPlay */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Settings")
	bool bAutoPlay = false;

	/** Playback volume (0-1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Volume = 1.0f;

	/** Smoothing factor for envelope follower (0 = instant, 1 = very smooth).
	 *  Higher values produce smoother but more delayed level readings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Settings", meta = (ClampMin = "0.0", ClampMax = "0.99"))
	float EnvelopeSmoothingFactor = 0.85f;

	/** Threshold for sending bass signals (0-1). Only sends OnBass when level exceeds this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BassSignalThreshold = 0.5f;

	/** Threshold for sending high signals (0-1). Only sends OnHigh when level exceeds this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HighSignalThreshold = 0.5f;

	// ========== State (Replicated) ==========

	/** Whether the analyzer is currently playing audio */
	UPROPERTY(BlueprintReadOnly, Category = "UW Audio|State", ReplicatedUsing = OnRep_IsPlaying)
	bool bIsPlaying = false;

	/** Current bass amplitude level (0-1) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Audio|State", Replicated)
	float CurrentBassLevel = 0.0f;

	/** Current mid amplitude level (0-1) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Audio|State", Replicated)
	float CurrentMidLevel = 0.0f;

	/** Current high amplitude level (0-1) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Audio|State", Replicated)
	float CurrentHighLevel = 0.0f;

	/** True on the frame a beat is detected */
	UPROPERTY(BlueprintReadOnly, Category = "UW Audio|State", Replicated)
	bool bBeatDetected = false;

	/** Overall loudness (0-1) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Audio|State", Replicated)
	float CurrentAmplitude = 0.0f;

	/** Current playback position in seconds */
	UPROPERTY(BlueprintReadOnly, Category = "UW Audio|State")
	float PlaybackPosition = 0.0f;

	// ========== Functions ==========

	/** Start audio playback and analysis */
	UFUNCTION(BlueprintCallable, Category = "UW Audio|Control")
	void Play();

	/** Stop audio playback and analysis */
	UFUNCTION(BlueprintCallable, Category = "UW Audio|Control")
	void Stop();

	/** Pause audio playback (preserves position) */
	UFUNCTION(BlueprintCallable, Category = "UW Audio|Control")
	void Pause();

	/** Set a new audio source */
	UFUNCTION(BlueprintCallable, Category = "UW Audio|Control")
	void SetAudioSource(USoundBase* NewSource);

	/** Get the current bass level (0-1) */
	UFUNCTION(BlueprintPure, Category = "UW Audio|Query")
	float GetBassLevel() const { return CurrentBassLevel; }

	/** Get the current mid level (0-1) */
	UFUNCTION(BlueprintPure, Category = "UW Audio|Query")
	float GetMidLevel() const { return CurrentMidLevel; }

	/** Get the current high level (0-1) */
	UFUNCTION(BlueprintPure, Category = "UW Audio|Query")
	float GetHighLevel() const { return CurrentHighLevel; }

	/** Get the overall amplitude (0-1) */
	UFUNCTION(BlueprintPure, Category = "UW Audio|Query")
	float GetAmplitude() const { return CurrentAmplitude; }

	/** Returns true on the frame a beat was detected */
	UFUNCTION(BlueprintPure, Category = "UW Audio|Query")
	bool IsBeatFrame() const { return bBeatDetected; }

	/** Is the analyzer currently playing? */
	UFUNCTION(BlueprintPure, Category = "UW Audio|Query")
	bool IsPlaying() const { return bIsPlaying; }

	/** Get the level for a specific audio channel */
	UFUNCTION(BlueprintPure, Category = "UW Audio|Query")
	float GetChannelLevel(EUWAudioChannel Channel) const;

	// ========== Events ==========

	/** Fired when a beat is detected */
	UPROPERTY(BlueprintAssignable, Category = "UW Audio|Events")
	FUWAudioAnalyzerBeatDelegate OnBeatDetected;

	/** Fired when a channel level changes significantly */
	UPROPERTY(BlueprintAssignable, Category = "UW Audio|Events")
	FUWAudioAnalyzerLevelDelegate OnLevelChanged;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Audio|Events", meta = (DisplayName = "On Beat Detected"))
	void K2_OnBeatDetected(float BeatIntensity);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Audio|Events", meta = (DisplayName = "On Playback Started"))
	void K2_OnPlaybackStarted();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Audio|Events", meta = (DisplayName = "On Playback Stopped"))
	void K2_OnPlaybackStopped();

	UFUNCTION()
	void OnRep_IsPlaying();

private:
	/** Whether audio is paused (distinct from stopped) */
	bool bIsPaused = false;

	/** Accumulated time since last analysis tick */
	float AnalysisAccumulator = 0.0f;

	// ---- Envelope follower state ----

	/** Raw amplitude from the audio component (pre-smoothing) */
	float RawAmplitude = 0.0f;

	/** Smoothed envelope for bass estimation */
	float SmoothedBass = 0.0f;

	/** Smoothed envelope for mid estimation */
	float SmoothedMid = 0.0f;

	/** Smoothed envelope for high estimation */
	float SmoothedHigh = 0.0f;

	// ---- Beat detection state ----

	/** Running average of amplitude for adaptive beat threshold */
	float AmplitudeAverage = 0.0f;

	/** Peak amplitude recently observed (for normalization) */
	float PeakAmplitude = 0.01f;

	/** Time since last detected beat (seconds) */
	float TimeSinceLastBeat = 0.0f;

	/** Minimum time between beats based on BPM (prevents double-trigger) */
	float MinBeatInterval = 0.0f;

	/** Whether the amplitude was above threshold on the previous analysis tick */
	bool bWasAboveThreshold = false;

	/** Playback start time (world seconds) for BPM beat prediction */
	float PlaybackStartTime = 0.0f;

	/** Number of BPM-predicted beats since playback start */
	int32 LastBPMBeatIndex = -1;

	// ---- Internal methods ----

	/** Sample the current audio amplitude from the audio component */
	float SampleAmplitude() const;

	/** Run the full analysis pass: envelope, beat detect, frequency estimation */
	void PerformAnalysis(float DeltaTime);

	/** Estimate frequency band levels from the amplitude envelope.
	 *  Uses a multi-rate envelope follower to separate bass/mid/high. */
	void EstimateFrequencyBands(float RawAmp, float DeltaTime);

	/** Detect beats using either BPM prediction or peak detection */
	void DetectBeat(float NormalizedAmplitude, float DeltaTime);

	/** Send output signals to all connected primitives */
	void SendAnalysisSignals();

	/** Callback when the audio component finishes playing */
	UFUNCTION()
	void OnAudioFinished();
};
