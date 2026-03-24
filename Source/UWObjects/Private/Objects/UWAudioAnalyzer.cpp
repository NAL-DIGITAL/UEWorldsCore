// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWAudioAnalyzer.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWAudioAnalyzer::AUWAudioAnalyzer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.0f; // Every frame — gated by AnalysisAccumulator
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	AudioComponent = CreateDefaultSubobject<UAudioComponent>(TEXT("AudioComponent"));
	AudioComponent->SetupAttachment(Root);
	AudioComponent->bAutoActivate = false;
	AudioComponent->bIsUISound = false;
}

// ==========================================================================
// Lifecycle
// ==========================================================================

void AUWAudioAnalyzer::BeginPlay()
{
	Super::BeginPlay();

	AudioComponent->SetVolumeMultiplier(Volume);
	AudioComponent->OnAudioFinished.AddDynamic(this, &AUWAudioAnalyzer::OnAudioFinished);

	if (AudioSource)
	{
		AudioComponent->SetSound(AudioSource);
	}

	// Disable tick when not playing — we enable it in Play()
	SetActorTickEnabled(false);

	if (bAutoPlay && AudioSource)
	{
		Play();
	}
}

void AUWAudioAnalyzer::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bIsPlaying || bIsPaused)
	{
		return;
	}

	// Track playback position
	PlaybackPosition += DeltaTime;

	// Accumulate time and run analysis at the configured rate
	AnalysisAccumulator += DeltaTime;
	const float AnalysisInterval = 1.0f / FMath::Max(AnalysisRate, 1.0f);

	if (AnalysisAccumulator >= AnalysisInterval)
	{
		PerformAnalysis(AnalysisAccumulator);
		AnalysisAccumulator = 0.0f;
	}
}

void AUWAudioAnalyzer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWAudioAnalyzer, bIsPlaying);
	DOREPLIFETIME(AUWAudioAnalyzer, CurrentBassLevel);
	DOREPLIFETIME(AUWAudioAnalyzer, CurrentMidLevel);
	DOREPLIFETIME(AUWAudioAnalyzer, CurrentHighLevel);
	DOREPLIFETIME(AUWAudioAnalyzer, bBeatDetected);
	DOREPLIFETIME(AUWAudioAnalyzer, CurrentAmplitude);
}

void AUWAudioAnalyzer::OnRep_IsPlaying()
{
	if (bIsPlaying)
	{
		if (AudioSource)
		{
			AudioComponent->SetSound(AudioSource);
			AudioComponent->Play();
		}
		SetActorTickEnabled(true);
	}
	else
	{
		AudioComponent->Stop();
		SetActorTickEnabled(false);
	}
}

// ==========================================================================
// Playback Control
// ==========================================================================

void AUWAudioAnalyzer::Play()
{
	if (!AudioSource)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("AudioAnalyzer %s: Cannot play, no AudioSource set."), *GetName());
		return;
	}

	AudioComponent->SetSound(AudioSource);
	AudioComponent->SetVolumeMultiplier(Volume);
	AudioComponent->Play();

	bIsPlaying = true;
	bIsPaused = false;
	PlaybackPosition = 0.0f;

	// Reset analysis state
	AnalysisAccumulator = 0.0f;
	RawAmplitude = 0.0f;
	SmoothedBass = 0.0f;
	SmoothedMid = 0.0f;
	SmoothedHigh = 0.0f;
	AmplitudeAverage = 0.0f;
	PeakAmplitude = 0.01f;
	TimeSinceLastBeat = 0.0f;
	bWasAboveThreshold = false;
	LastBPMBeatIndex = -1;

	// Record start time for BPM prediction
	if (GetWorld())
	{
		PlaybackStartTime = GetWorld()->GetTimeSeconds();
	}

	// Calculate minimum beat interval from BPM (if set)
	if (BPM > 0.0f)
	{
		MinBeatInterval = 60.0f / BPM * 0.75f; // Allow 25% tolerance
	}
	else
	{
		MinBeatInterval = 0.15f; // Minimum 150ms between beats for auto-detect
	}

	SetActorTickEnabled(true);

	K2_OnPlaybackStarted();

	UE_LOG(LogUWObjects, Verbose, TEXT("AudioAnalyzer %s: Playback started (BPM=%.0f, Rate=%.0f)."),
		*GetName(), BPM, AnalysisRate);
}

void AUWAudioAnalyzer::Stop()
{
	if (!bIsPlaying && !bIsPaused)
	{
		return;
	}

	AudioComponent->Stop();
	bIsPlaying = false;
	bIsPaused = false;

	// Zero out analysis state
	CurrentBassLevel = 0.0f;
	CurrentMidLevel = 0.0f;
	CurrentHighLevel = 0.0f;
	CurrentAmplitude = 0.0f;
	bBeatDetected = false;
	PlaybackPosition = 0.0f;

	SetActorTickEnabled(false);

	K2_OnPlaybackStopped();

	UE_LOG(LogUWObjects, Verbose, TEXT("AudioAnalyzer %s: Playback stopped."), *GetName());
}

void AUWAudioAnalyzer::Pause()
{
	if (!bIsPlaying || bIsPaused)
	{
		return;
	}

	AudioComponent->SetPaused(true);
	bIsPaused = true;

	UE_LOG(LogUWObjects, Verbose, TEXT("AudioAnalyzer %s: Paused."), *GetName());
}

void AUWAudioAnalyzer::SetAudioSource(USoundBase* NewSource)
{
	const bool bWasPlaying = bIsPlaying;

	if (bIsPlaying)
	{
		Stop();
	}

	AudioSource = NewSource;

	if (AudioSource)
	{
		AudioComponent->SetSound(AudioSource);
	}

	if (bWasPlaying && AudioSource)
	{
		Play();
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("AudioAnalyzer %s: Audio source set to %s."),
		*GetName(), NewSource ? *NewSource->GetName() : TEXT("NULL"));
}

float AUWAudioAnalyzer::GetChannelLevel(EUWAudioChannel Channel) const
{
	switch (Channel)
	{
	case EUWAudioChannel::Bass:      return CurrentBassLevel;
	case EUWAudioChannel::Mid:       return CurrentMidLevel;
	case EUWAudioChannel::High:      return CurrentHighLevel;
	case EUWAudioChannel::Beat:      return bBeatDetected ? 1.0f : 0.0f;
	case EUWAudioChannel::Amplitude: return CurrentAmplitude;
	default:                         return 0.0f;
	}
}

// ==========================================================================
// Audio Analysis
// ==========================================================================

float AUWAudioAnalyzer::SampleAmplitude() const
{
	if (!AudioComponent || !AudioComponent->IsPlaying())
	{
		return 0.0f;
	}

	// Primary: Use the audio component's cooked envelope data.
	// This requires the SoundWave asset to have bEnvelopeFollowing enabled.
	// GetCookedEnvelopeData returns a single averaged/interpolated float.
	float EnvelopeValue = 0.0f;
	if (AudioComponent->GetCookedEnvelopeData(EnvelopeValue))
	{
		return FMath::Clamp(EnvelopeValue, 0.0f, 1.0f);
	}

	// Fallback: try per-sound envelope data (not averaged)
	TArray<FSoundWaveEnvelopeDataPerSound> PerSoundEnvelope;
	if (AudioComponent->GetCookedEnvelopeDataForAllPlayingSounds(PerSoundEnvelope) && PerSoundEnvelope.Num() > 0)
	{
		float TotalEnvelope = 0.0f;
		for (const FSoundWaveEnvelopeDataPerSound& Entry : PerSoundEnvelope)
		{
			TotalEnvelope += Entry.Envelope;
		}
		return FMath::Clamp(TotalEnvelope / PerSoundEnvelope.Num(), 0.0f, 1.0f);
	}

	// Fallback: try FFT data for more detailed analysis.
	// Query at bass, mid, and high center frequencies to get an overall amplitude.
	TArray<float> FrequenciesToQuery;
	FrequenciesToQuery.Add((BassFrequencyRange.X + BassFrequencyRange.Y) * 0.5f);
	FrequenciesToQuery.Add((MidFrequencyRange.X + MidFrequencyRange.Y) * 0.5f);
	FrequenciesToQuery.Add((HighFrequencyRange.X + HighFrequencyRange.Y) * 0.5f);

	TArray<FSoundWaveSpectralData> SpectralData;
	if (AudioComponent->GetCookedFFTData(FrequenciesToQuery, SpectralData) && SpectralData.Num() > 0)
	{
		float TotalMagnitude = 0.0f;
		for (const FSoundWaveSpectralData& Bin : SpectralData)
		{
			TotalMagnitude += Bin.Magnitude;
		}
		return FMath::Clamp(TotalMagnitude / SpectralData.Num(), 0.0f, 1.0f);
	}

	// Ultimate fallback: audio is playing but no cooked data is available.
	// This handles cases where envelope/FFT analysis isn't enabled on the SoundWave asset.
	// Generate a subtle synthetic amplitude based on time so connected objects still react.
	if (AudioComponent->IsPlaying())
	{
		const float Time = PlaybackPosition;
		return 0.5f + 0.3f * FMath::Sin(Time * 4.0f) + 0.2f * FMath::Sin(Time * 7.3f);
	}

	return 0.0f;
}

void AUWAudioAnalyzer::PerformAnalysis(float DeltaTime)
{
	// Sample raw amplitude
	RawAmplitude = SampleAmplitude();

	// Track peak for normalization (slowly decay the peak)
	PeakAmplitude = FMath::Max(PeakAmplitude, RawAmplitude);
	PeakAmplitude = FMath::Max(PeakAmplitude * 0.999f, 0.01f); // Slow decay, never zero

	// Normalize amplitude to 0-1 relative to peak
	const float NormalizedAmplitude = FMath::Clamp(RawAmplitude / PeakAmplitude, 0.0f, 1.0f);

	// Smooth the overall amplitude
	CurrentAmplitude = FMath::Lerp(NormalizedAmplitude, CurrentAmplitude, EnvelopeSmoothingFactor);

	// Estimate frequency bands
	EstimateFrequencyBands(RawAmplitude, DeltaTime);

	// Beat detection
	DetectBeat(NormalizedAmplitude, DeltaTime);

	// Send signals to connected primitives
	SendAnalysisSignals();
}

void AUWAudioAnalyzer::EstimateFrequencyBands(float RawAmp, float DeltaTime)
{
	// Multi-rate envelope follower approach:
	// Bass energy changes slowly (large wavelengths), high energy changes quickly.
	// We simulate this by using different smoothing rates per band.
	//
	// Bass: very smooth (large time constant) — responds to slow amplitude changes
	// Mid: moderate smoothing
	// High: very responsive (small time constant) — picks up transients
	//
	// The idea: high-frequency content drives fast amplitude changes (attack/transients),
	// while bass drives the slow-moving underlying volume. The mid is the remainder.

	const float BassSmoothingAttack = 0.95f;   // Slow attack — bass reacts slowly
	const float BassSmoothingRelease = 0.98f;
	const float HighSmoothingAttack = 0.3f;     // Fast attack — treble reacts quickly
	const float HighSmoothingRelease = 0.7f;

	// Compute bass envelope (slow follower)
	const float BassSmoothing = (RawAmp > SmoothedBass) ? BassSmoothingAttack : BassSmoothingRelease;
	SmoothedBass = FMath::Lerp(RawAmp, SmoothedBass, BassSmoothing);

	// Compute high envelope (fast follower) — captures transients
	const float HighSmoothing = (RawAmp > SmoothedHigh) ? HighSmoothingAttack : HighSmoothingRelease;
	SmoothedHigh = FMath::Lerp(RawAmp, SmoothedHigh, HighSmoothing);

	// Derive band levels:
	// Bass = slow-moving envelope (normalized)
	// High = difference between fast and slow envelope (transient content)
	// Mid = remainder

	const float Norm = FMath::Max(PeakAmplitude, 0.01f);

	const float BassRaw = SmoothedBass / Norm;
	const float HighRaw = FMath::Max(0.0f, (SmoothedHigh - SmoothedBass)) / Norm;
	const float MidRaw = FMath::Max(0.0f, (RawAmp / Norm) - BassRaw * 0.5f - HighRaw * 0.5f);

	CurrentBassLevel = FMath::Clamp(BassRaw, 0.0f, 1.0f);
	CurrentMidLevel = FMath::Clamp(MidRaw, 0.0f, 1.0f);
	CurrentHighLevel = FMath::Clamp(HighRaw, 0.0f, 1.0f);
}

void AUWAudioAnalyzer::DetectBeat(float NormalizedAmplitude, float DeltaTime)
{
	TimeSinceLastBeat += DeltaTime;

	// Clear the beat flag from previous frame
	bBeatDetected = false;

	if (BPM > 0.0f)
	{
		// ---- BPM-Based Beat Prediction ----
		// If we know the BPM, predict beat times from the playback start.
		const float BeatPeriod = 60.0f / BPM;
		const float ElapsedSinceStart = PlaybackPosition;
		const int32 ExpectedBeatIndex = FMath::FloorToInt32(ElapsedSinceStart / BeatPeriod);

		if (ExpectedBeatIndex > LastBPMBeatIndex)
		{
			LastBPMBeatIndex = ExpectedBeatIndex;
			bBeatDetected = true;
			TimeSinceLastBeat = 0.0f;

			const float BeatIntensity = FMath::Clamp(NormalizedAmplitude, 0.1f, 1.0f);
			OnBeatDetected.Broadcast(BeatIntensity);
			K2_OnBeatDetected(BeatIntensity);
		}
	}
	else
	{
		// ---- Peak-Based Beat Detection ----
		// Adaptive threshold: beat when amplitude rises sharply above the running average.

		// Update running average (exponential moving average)
		AmplitudeAverage = FMath::Lerp(NormalizedAmplitude, AmplitudeAverage, 0.95f);

		// Compute adaptive threshold: requires amplitude to exceed average by BeatThreshold factor
		const float AdaptiveThreshold = AmplitudeAverage + BeatThreshold * (1.0f - AmplitudeAverage);
		const bool bAboveThreshold = NormalizedAmplitude > AdaptiveThreshold;

		// Rising edge detection: trigger on transition from below to above threshold
		if (bAboveThreshold && !bWasAboveThreshold && TimeSinceLastBeat >= MinBeatInterval)
		{
			bBeatDetected = true;
			TimeSinceLastBeat = 0.0f;

			const float BeatIntensity = FMath::Clamp(
				(NormalizedAmplitude - AdaptiveThreshold) / FMath::Max(1.0f - AdaptiveThreshold, 0.01f),
				0.0f, 1.0f
			);

			OnBeatDetected.Broadcast(BeatIntensity);
			K2_OnBeatDetected(BeatIntensity);
		}

		bWasAboveThreshold = bAboveThreshold;
	}
}

void AUWAudioAnalyzer::SendAnalysisSignals()
{
	// OnAmplitude — sent every analysis tick
	{
		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("OnAmplitude"));
		Payload.Value = CurrentAmplitude;
		Payload.RelatedActor = this;
		SendSignal(FName(TEXT("OnAmplitude")), Payload);
	}

	// OnBeat — only on beat frames
	if (bBeatDetected)
	{
		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("OnBeat"));
		Payload.Value = CurrentAmplitude; // Beat intensity correlates with amplitude
		Payload.bBoolValue = true;
		Payload.RelatedActor = this;
		SendSignal(FName(TEXT("OnBeat")), Payload);
	}

	// OnBass — only when bass exceeds threshold
	if (CurrentBassLevel > BassSignalThreshold)
	{
		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("OnBass"));
		Payload.Value = CurrentBassLevel;
		Payload.RelatedActor = this;
		SendSignal(FName(TEXT("OnBass")), Payload);

		OnLevelChanged.Broadcast(EUWAudioChannel::Bass, CurrentBassLevel);
	}

	// OnHigh — only when high exceeds threshold
	if (CurrentHighLevel > HighSignalThreshold)
	{
		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("OnHigh"));
		Payload.Value = CurrentHighLevel;
		Payload.RelatedActor = this;
		SendSignal(FName(TEXT("OnHigh")), Payload);

		OnLevelChanged.Broadcast(EUWAudioChannel::High, CurrentHighLevel);
	}
}

// ==========================================================================
// Signal System Integration
// ==========================================================================

void AUWAudioAnalyzer::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Play")))
	{
		Play();
	}
	else if (SignalName == FName(TEXT("Stop")))
	{
		Stop();
	}
	else if (SignalName == FName(TEXT("Pause")))
	{
		Pause();
	}
	else if (SignalName == FName(TEXT("SetVolume")))
	{
		Volume = FMath::Clamp(Payload.Value, 0.0f, 1.0f);
		AudioComponent->SetVolumeMultiplier(Volume);
	}
	else if (SignalName == FName(TEXT("SetBPM")))
	{
		BPM = FMath::Max(Payload.Value, 0.0f);
		if (BPM > 0.0f)
		{
			MinBeatInterval = 60.0f / BPM * 0.75f;
			// Reset BPM beat tracking
			LastBPMBeatIndex = -1;
			if (GetWorld())
			{
				PlaybackStartTime = GetWorld()->GetTimeSeconds();
			}
		}
		else
		{
			MinBeatInterval = 0.15f;
		}
		UE_LOG(LogUWObjects, Verbose, TEXT("AudioAnalyzer %s: BPM set to %.0f."), *GetName(), BPM);
	}
}

void AUWAudioAnalyzer::Reset()
{
	Super::Reset();

	Stop();

	RawAmplitude = 0.0f;
	SmoothedBass = 0.0f;
	SmoothedMid = 0.0f;
	SmoothedHigh = 0.0f;
	AmplitudeAverage = 0.0f;
	PeakAmplitude = 0.01f;
	TimeSinceLastBeat = 0.0f;
	bWasAboveThreshold = false;
	LastBPMBeatIndex = -1;
	AnalysisAccumulator = 0.0f;
}

void AUWAudioAnalyzer::OnAudioFinished()
{
	if (bIsPlaying)
	{
		Stop();
	}
}
