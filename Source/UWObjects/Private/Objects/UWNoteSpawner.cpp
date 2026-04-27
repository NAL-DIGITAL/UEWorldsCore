// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWNoteSpawner.h"
#include "Objects/UWTimingJudgeComponent.h"
#include "Components/AudioComponent.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWNoteSpawner::AUWNoteSpawner()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.0f;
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

void AUWNoteSpawner::BeginPlay()
{
	Super::BeginPlay();

	AudioComponent->SetVolumeMultiplier(Volume);
	AudioComponent->OnAudioFinished.AddDynamic(this, &AUWNoteSpawner::OnMusicFinished);

	FindTimingJudge();

	// Disable tick when not playing — we enable it in StartPlayback()
	SetActorTickEnabled(false);

	if (bAutoPlay && BeatMap && BeatMap->Music)
	{
		StartPlayback();
	}
}

void AUWNoteSpawner::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Unbind the dynamic delegate to avoid a dangling callback if the AudioComponent
	// outlives this actor (or vice-versa during seamless travel / world tear-down).
	if (AudioComponent)
	{
		AudioComponent->OnAudioFinished.RemoveDynamic(this, &AUWNoteSpawner::OnMusicFinished);
	}

	Super::EndPlay(EndPlayReason);
}

void AUWNoteSpawner::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bPlaying || bPaused)
	{
		return;
	}

	if (!BeatMap)
	{
		return;
	}

	PlaybackPosition += DeltaTime;

	// Check if we need to spawn upcoming notes.
	// A note should be spawned when: PlaybackPosition + TravelTime >= Note.TimeStamp
	// i.e., we need to spawn it TravelTime seconds before its intended hit time.
	const TArray<FUWBeatNote>& Notes = BeatMap->Notes;

	while (NextNoteIndex < Notes.Num())
	{
		const FUWBeatNote& Note = Notes[NextNoteIndex];

		// Spawn time: the note needs to be spawned TravelTime seconds before its hit time
		const float SpawnTime = Note.TimeStamp - TravelTime;

		if (PlaybackPosition >= SpawnTime)
		{
			// Spawn the note actor
			AActor* NoteActor = SpawnNoteActor(Note);

			// Register with timing judge
			RegisterNoteWithJudge(Note);

			// Send signal to connected primitives
			{
				FUWSignalPayload Payload;
				Payload.SignalName = FName(TEXT("NoteSpawned"));
				Payload.Value = static_cast<float>(Note.Lane);
				Payload.bBoolValue = true;
				Payload.RelatedActor = NoteActor;
				Payload.CustomFloats.Add(FName(TEXT("Lane")), static_cast<float>(Note.Lane));
				Payload.CustomFloats.Add(FName(TEXT("TimeStamp")), Note.TimeStamp);
				Payload.CustomFloats.Add(FName(TEXT("NoteType")), static_cast<float>(Note.NoteType));
				Payload.CustomFloats.Add(FName(TEXT("Duration")), Note.Duration);
				SendSignal(FName(TEXT("NoteSpawned")), Payload);
			}

			// Fire delegates
			OnNoteSpawned.Broadcast(this, Note);
			K2_OnNoteSpawned(Note, NoteActor);

			++NextNoteIndex;
		}
		else
		{
			// Notes are sorted by timestamp — no more to spawn this frame
			break;
		}
	}

	// Check if all notes have been spawned
	if (!bAllNotesSpawned && NextNoteIndex >= Notes.Num())
	{
		bAllNotesSpawned = true;

		FUWSignalPayload CompletePayload;
		CompletePayload.SignalName = FName(TEXT("SongComplete"));
		CompletePayload.bBoolValue = true;
		CompletePayload.RelatedActor = this;
		SendSignal(FName(TEXT("SongComplete")), CompletePayload);

		OnSongComplete.Broadcast(this);
		K2_OnSongComplete();

		UE_LOG(LogUWObjects, Verbose, TEXT("NoteSpawner %s: All %d notes spawned."),
			*GetName(), Notes.Num());
	}

	// Process missed notes on the timing judge (it needs our playback time)
	if (CachedTimingJudge)
	{
		CachedTimingJudge->ProcessMissedNotes(PlaybackPosition);
	}

	// Periodically clean up destroyed note actors
	CleanupNoteActors();
}

void AUWNoteSpawner::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWNoteSpawner, PlaybackPosition);
	DOREPLIFETIME(AUWNoteSpawner, bPlaying);
}

void AUWNoteSpawner::OnRep_Playing()
{
	if (bPlaying)
	{
		if (BeatMap && BeatMap->Music)
		{
			AudioComponent->SetSound(BeatMap->Music);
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

void AUWNoteSpawner::StartPlayback()
{
	if (!BeatMap)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("NoteSpawner %s: Cannot start, no BeatMap set."), *GetName());
		return;
	}

	if (!BeatMap->Music)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("NoteSpawner %s: Cannot start, BeatMap has no Music."), *GetName());
		return;
	}

	// Ensure notes are sorted
	BeatMap->SortNotes();

	// Reset playback state
	PlaybackPosition = 0.f;
	NextNoteIndex = 0;
	bPaused = false;
	bAllNotesSpawned = false;
	bPlaying = true;

	// Clean up any leftover note actors from previous playback
	for (const TWeakObjectPtr<AActor>& WeakActor : SpawnedNoteActors)
	{
		if (AActor* Actor = WeakActor.Get())
		{
			Actor->Destroy();
		}
	}
	SpawnedNoteActors.Empty();

	// Find timing judge if not cached
	FindTimingJudge();
	if (CachedTimingJudge)
	{
		CachedTimingJudge->ResetStats();
	}

	// Start music
	AudioComponent->SetSound(BeatMap->Music);
	AudioComponent->SetVolumeMultiplier(Volume);
	AudioComponent->Play();

	SetActorTickEnabled(true);

	OnSongStarted.Broadcast(this);
	K2_OnSongStarted();

	UE_LOG(LogUWObjects, Verbose, TEXT("NoteSpawner %s: Playback started. BeatMap=%s, Notes=%d, TravelTime=%.2f."),
		*GetName(), *BeatMap->SongTitle, BeatMap->Notes.Num(), TravelTime);
}

void AUWNoteSpawner::StopPlayback()
{
	if (!bPlaying && !bPaused)
	{
		return;
	}

	AudioComponent->Stop();
	bPlaying = false;
	bPaused = false;
	PlaybackPosition = 0.f;
	NextNoteIndex = 0;
	bAllNotesSpawned = false;

	SetActorTickEnabled(false);

	UE_LOG(LogUWObjects, Verbose, TEXT("NoteSpawner %s: Playback stopped."), *GetName());
}

void AUWNoteSpawner::PausePlayback()
{
	if (!bPlaying || bPaused)
	{
		return;
	}

	AudioComponent->SetPaused(true);
	bPaused = true;

	UE_LOG(LogUWObjects, Verbose, TEXT("NoteSpawner %s: Paused at %.2fs."), *GetName(), PlaybackPosition);
}

void AUWNoteSpawner::ResumePlayback()
{
	if (!bPaused)
	{
		return;
	}

	AudioComponent->SetPaused(false);
	bPaused = false;

	UE_LOG(LogUWObjects, Verbose, TEXT("NoteSpawner %s: Resumed at %.2fs."), *GetName(), PlaybackPosition);
}

float AUWNoteSpawner::GetPlaybackProgress() const
{
	if (!BeatMap)
	{
		return 0.f;
	}

	const float Duration = BeatMap->GetDuration();
	if (Duration <= 0.f)
	{
		return 0.f;
	}

	return FMath::Clamp(PlaybackPosition / Duration, 0.f, 1.f);
}

// ==========================================================================
// Note Spawning
// ==========================================================================

AActor* AUWNoteSpawner::SpawnNoteActor(const FUWBeatNote& Note)
{
	if (!NoteActorClass)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("NoteSpawner %s: No NoteActorClass set, cannot spawn note."), *GetName());
		return nullptr;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	const FVector SpawnLocation = GetNoteSpawnLocation(Note.Lane);
	const FRotator SpawnRotation = GetActorRotation();

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AActor* NoteActor = World->SpawnActor<AActor>(NoteActorClass, SpawnLocation, SpawnRotation, SpawnParams);
	if (!NoteActor)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("NoteSpawner %s: Failed to spawn note actor for lane %d."), *GetName(), Note.Lane);
		return nullptr;
	}

	// Track the spawned actor
	SpawnedNoteActors.Add(NoteActor);

	// Configure the note actor via Blueprint-overridable function
	ConfigureNoteActor(NoteActor, Note);

	return NoteActor;
}

void AUWNoteSpawner::ConfigureNoteActor_Implementation(AActor* NoteActor, const FUWBeatNote& Note)
{
	if (!NoteActor)
	{
		return;
	}

	// Notes travel from spawn point toward the hit zone (at the spawner's location).
	// The travel speed is fixed at 1000 u/s, so the spawn distance = 1000 * TravelTime.
	// Velocity = TravelDirection.GetSafeNormal() * 1000.

	const FVector NormalizedDir = TravelDirection.GetSafeNormal();
	if (NormalizedDir.IsNearlyZero())
	{
		return;
	}

	const float TravelSpeed = 1000.0f;
	const FVector Velocity = NormalizedDir * TravelSpeed;

	// If the spawned actor simulates physics, apply velocity directly.
	// Otherwise, store velocity in actor tags for Blueprint/Tick-based movement.
	UPrimitiveComponent* PrimComp = Cast<UPrimitiveComponent>(NoteActor->GetRootComponent());
	if (PrimComp && PrimComp->IsSimulatingPhysics())
	{
		PrimComp->SetPhysicsLinearVelocity(Velocity);
	}
	else
	{
		// Blueprint subclasses should override ConfigureNoteActor for custom movement.
		// Tags provide velocity data for simple Tick-based movement scripts.
		NoteActor->Tags.Add(*FString::Printf(TEXT("NoteVelX=%.2f"), Velocity.X));
		NoteActor->Tags.Add(*FString::Printf(TEXT("NoteVelY=%.2f"), Velocity.Y));
		NoteActor->Tags.Add(*FString::Printf(TEXT("NoteVelZ=%.2f"), Velocity.Z));
	}

	// Add metadata tags
	NoteActor->Tags.Add(*FString::Printf(TEXT("NoteLane=%d"), Note.Lane));
	NoteActor->Tags.Add(*FString::Printf(TEXT("NoteType=%d"), static_cast<int32>(Note.NoteType)));

	if (Note.NoteType == EUWNoteType::Hold)
	{
		NoteActor->Tags.Add(*FString::Printf(TEXT("NoteDuration=%.3f"), Note.Duration));
	}
	else if (Note.NoteType == EUWNoteType::Swipe)
	{
		NoteActor->Tags.Add(*FString::Printf(TEXT("NoteDirection=%d"), Note.Direction));
	}

	// Set lifespan: destroy after TravelTime + generous buffer for late hits
	NoteActor->SetLifeSpan(TravelTime + 1.0f);
}

FVector AUWNoteSpawner::GetNoteSpawnLocation(int32 Lane) const
{
	const FVector ActorLoc = GetActorLocation();
	const FVector NormalizedDir = TravelDirection.GetSafeNormal();
	const FVector LaneAxisDir = GetLaneAxis();

	// The note spawns far enough away that it arrives at the hit zone after TravelTime seconds.
	// Speed is chosen so the note covers LaneSpacing * LaneCount distance in TravelTime.
	// Use a fixed speed of 1000 units/second as the baseline travel speed.
	const float TravelSpeed = 1000.0f;
	const float SpawnDistance = TravelSpeed * TravelTime;

	// Center the lanes around the spawner's position
	const int32 LaneCount = BeatMap ? BeatMap->LaneCount : 4;
	const float LaneOffset = (Lane - (LaneCount - 1) * 0.5f) * LaneSpacing;

	// Spawn point = actor location - TravelDirection * SpawnDistance + LaneAxis * LaneOffset
	// Notes travel from spawn point toward the spawner along TravelDirection
	return ActorLoc - NormalizedDir * SpawnDistance + LaneAxisDir * LaneOffset;
}

FVector AUWNoteSpawner::GetLaneAxis() const
{
	const FVector NormalizedDir = TravelDirection.GetSafeNormal();

	// Perpendicular axis in the horizontal plane
	// If TravelDirection is along X, lanes run along Y
	// If TravelDirection is along Y, lanes run along X
	FVector LaneAxis = FVector::CrossProduct(NormalizedDir, FVector::UpVector);
	if (LaneAxis.IsNearlyZero())
	{
		// TravelDirection is vertical — use forward as lane axis
		LaneAxis = FVector::ForwardVector;
	}
	return LaneAxis.GetSafeNormal();
}

// ==========================================================================
// Timing Judge Integration
// ==========================================================================

void AUWNoteSpawner::FindTimingJudge()
{
	// First, check on self
	CachedTimingJudge = FindComponentByClass<UUWTimingJudgeComponent>();
	if (CachedTimingJudge)
	{
		return;
	}

	// Then check connected primitives
	for (const TObjectPtr<AUWPrimitive>& Connected : ConnectedPrimitives)
	{
		if (Connected)
		{
			CachedTimingJudge = Connected->FindComponentByClass<UUWTimingJudgeComponent>();
			if (CachedTimingJudge)
			{
				return;
			}
		}
	}
}

void AUWNoteSpawner::RegisterNoteWithJudge(const FUWBeatNote& Note)
{
	if (CachedTimingJudge)
	{
		CachedTimingJudge->RegisterExpectedNote(Note.TimeStamp, Note.Lane, Note.NoteType);
	}
}

// ==========================================================================
// Cleanup
// ==========================================================================

void AUWNoteSpawner::CleanupNoteActors()
{
	SpawnedNoteActors.RemoveAll([](const TWeakObjectPtr<AActor>& WeakActor)
	{
		return !WeakActor.IsValid();
	});
}

// ==========================================================================
// Signal System Integration
// ==========================================================================

void AUWNoteSpawner::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Play")))
	{
		StartPlayback();
	}
	else if (SignalName == FName(TEXT("Stop")))
	{
		StopPlayback();
	}
	else if (SignalName == FName(TEXT("Pause")))
	{
		PausePlayback();
	}
	else if (SignalName == FName(TEXT("Resume")))
	{
		ResumePlayback();
	}
	else if (SignalName == FName(TEXT("SetVolume")))
	{
		Volume = FMath::Clamp(Payload.Value, 0.0f, 1.0f);
		AudioComponent->SetVolumeMultiplier(Volume);
	}
}

void AUWNoteSpawner::Reset()
{
	Super::Reset();

	StopPlayback();

	// Destroy all spawned note actors
	for (const TWeakObjectPtr<AActor>& WeakActor : SpawnedNoteActors)
	{
		if (AActor* Actor = WeakActor.Get())
		{
			Actor->Destroy();
		}
	}
	SpawnedNoteActors.Empty();

	if (CachedTimingJudge)
	{
		CachedTimingJudge->ResetStats();
	}
}

void AUWNoteSpawner::OnMusicFinished()
{
	if (!bPlaying)
	{
		return;
	}

	if (bLoop)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("NoteSpawner %s: Looping playback."), *GetName());
		StartPlayback();
	}
	else
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("NoteSpawner %s: Music finished."), *GetName());
		StopPlayback();
	}
}
