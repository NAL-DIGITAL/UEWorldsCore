// Copyright NALWorlds Team. All Rights Reserved.

#include "Spectator/UWSpectatorSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/SpectatorPawn.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/DemoNetDriver.h"
#include "Kismet/GameplayStatics.h"
#include "UWGameplay.h"

// ============================================================================
// Lifecycle
// ============================================================================

void UUWSpectatorSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogUWGameplay, Log, TEXT("UWSpectatorSubsystem initialized."));
}

void UUWSpectatorSubsystem::Deinitialize()
{
	// Clean up all spectator states
	TArray<TObjectPtr<APlayerController>> ActiveSpectators;
	SpectatorData.GetKeys(ActiveSpectators);
	for (APlayerController* PC : ActiveSpectators)
	{
		if (IsValid(PC))
		{
			ExitSpectatorMode(PC);
		}
	}
	SpectatorData.Empty();
	CachedPawns.Empty();

	// Stop any active recording
	if (ReplayState == EUWReplayState::Recording)
	{
		StopRecording();
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWSpectatorSubsystem deinitialized."));
	Super::Deinitialize();
}

void UUWSpectatorSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	TickKillCams(DeltaTime);
	TickSpectatorCameras(DeltaTime);
	TickRecording(DeltaTime);
}

TStatId UUWSpectatorSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWSpectatorSubsystem, STATGROUP_Tickables);
}

// ============================================================================
// Player Management
// ============================================================================

void UUWSpectatorSubsystem::EnterSpectatorMode(APlayerController* PC, EUWSpectatorMode InitialMode)
{
	if (!IsValid(PC))
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWSpectatorSubsystem::EnterSpectatorMode - Null or invalid player controller."));
		return;
	}

	if (SpectatorData.Contains(PC))
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWSpectatorSubsystem::EnterSpectatorMode - %s is already spectating."),
			*PC->GetName());
		return;
	}

	// Validate mode against settings
	EUWSpectatorMode ResolvedMode = InitialMode;
	if (ResolvedMode == EUWSpectatorMode::FreeCam && !SpectatorSettings.bAllowFreeCam)
	{
		ResolvedMode = EUWSpectatorMode::FollowPlayer;
	}
	if (ResolvedMode == EUWSpectatorMode::FirstPerson && !SpectatorSettings.bAllowFirstPerson)
	{
		ResolvedMode = EUWSpectatorMode::FollowPlayer;
	}

	// Cache the current pawn so we can restore it later
	APawn* CurrentPawn = PC->GetPawn();
	if (CurrentPawn)
	{
		CachedPawns.Add(PC, CurrentPawn);
	}

	// Create spectator state
	FUWSpectatorState NewState;
	NewState.Mode = ResolvedMode;

	// Store current camera transform for free cam starting position
	if (CurrentPawn)
	{
		NewState.FreeCamTransform = CurrentPawn->GetActorTransform();
	}
	else
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
		NewState.FreeCamTransform = FTransform(ViewRotation, ViewLocation);
	}

	// If entering a follow mode, pick the first available target
	if (ResolvedMode != EUWSpectatorMode::FreeCam && ResolvedMode != EUWSpectatorMode::Cinematic && ResolvedMode != EUWSpectatorMode::EventCam)
	{
		TArray<APlayerState*> Targets = BuildSpectatableList();
		if (Targets.Num() > 0)
		{
			NewState.FollowTarget = Targets[0];
		}
	}

	SpectatorData.Add(PC, NewState);

	// Use UE's built-in spectator pawn: switch the PC to spectator state
	PC->ChangeState(NAME_Spectating);

	// Spawn and possess a SpectatorPawn for free camera movement
	if (UWorld* World = GetWorld())
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = PC;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		ASpectatorPawn* SpectatorPawn = World->SpawnActor<ASpectatorPawn>(
			ASpectatorPawn::StaticClass(),
			NewState.FreeCamTransform.GetLocation(),
			NewState.FreeCamTransform.GetRotation().Rotator(),
			SpawnParams);

		if (SpectatorPawn)
		{
			PC->Possess(SpectatorPawn);
		}
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWSpectatorSubsystem: %s entered spectator mode (Mode=%d)."),
		*PC->GetName(), static_cast<int32>(ResolvedMode));
}

void UUWSpectatorSubsystem::ExitSpectatorMode(APlayerController* PC)
{
	if (!IsValid(PC))
	{
		return;
	}

	FUWSpectatorState* State = SpectatorData.Find(PC);
	if (!State)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWSpectatorSubsystem::ExitSpectatorMode - %s is not spectating."),
			*PC->GetName());
		return;
	}

	// Destroy the spectator pawn
	APawn* SpectatorPawn = PC->GetPawn();
	if (SpectatorPawn && SpectatorPawn->IsA<ASpectatorPawn>())
	{
		PC->UnPossess();
		SpectatorPawn->Destroy();
	}

	// Restore original pawn if available
	TWeakObjectPtr<APawn>* CachedPawn = CachedPawns.Find(PC);
	if (CachedPawn && CachedPawn->IsValid())
	{
		PC->Possess(CachedPawn->Get());
	}

	// Switch back to playing state
	PC->ChangeState(NAME_Playing);

	CachedPawns.Remove(PC);
	SpectatorData.Remove(PC);

	UE_LOG(LogUWGameplay, Log, TEXT("UWSpectatorSubsystem: %s exited spectator mode."), *PC->GetName());
}

bool UUWSpectatorSubsystem::IsSpectating(APlayerController* PC) const
{
	return IsValid(PC) && SpectatorData.Contains(PC);
}

TArray<APlayerController*> UUWSpectatorSubsystem::GetSpectators() const
{
	TArray<TObjectPtr<APlayerController>> KeysRaw;
	SpectatorData.GetKeys(KeysRaw);
	TArray<APlayerController*> Result;
	for (const auto& Key : KeysRaw) { Result.Add(Key.Get()); }

	// Filter out any stale entries
	Result.RemoveAll([](APlayerController* PC) { return !IsValid(PC); });

	return Result;
}

TArray<APlayerState*> UUWSpectatorSubsystem::GetSpectatablePlayers() const
{
	return BuildSpectatableList();
}

// ============================================================================
// Camera Control
// ============================================================================

void UUWSpectatorSubsystem::SetSpectatorMode(APlayerController* PC, EUWSpectatorMode NewMode)
{
	if (!IsValid(PC))
	{
		return;
	}

	FUWSpectatorState* State = SpectatorData.Find(PC);
	if (!State)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWSpectatorSubsystem::SetSpectatorMode - %s is not spectating."),
			*PC->GetName());
		return;
	}

	// Validate mode against permissions
	if (NewMode == EUWSpectatorMode::FreeCam && !SpectatorSettings.bAllowFreeCam)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWSpectatorSubsystem: FreeCam not allowed by current settings."));
		return;
	}
	if (NewMode == EUWSpectatorMode::FirstPerson && !SpectatorSettings.bAllowFirstPerson)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWSpectatorSubsystem: FirstPerson not allowed by current settings."));
		return;
	}

	if (State->Mode == NewMode)
	{
		return;
	}

	const EUWSpectatorMode OldMode = State->Mode;

	// If leaving FreeCam, save the current transform so we can return to it
	if (OldMode == EUWSpectatorMode::FreeCam)
	{
		if (APawn* Pawn = PC->GetPawn())
		{
			State->FreeCamTransform = Pawn->GetActorTransform();
		}
	}

	State->Mode = NewMode;

	// If entering a follow-based mode, ensure we have a target
	if (NewMode == EUWSpectatorMode::FollowPlayer || NewMode == EUWSpectatorMode::FirstPerson || NewMode == EUWSpectatorMode::OrbitPlayer)
	{
		if (!State->FollowTarget.IsValid())
		{
			TArray<APlayerState*> Targets = BuildSpectatableList();
			if (Targets.Num() > 0)
			{
				State->FollowTarget = Targets[0];
				OnFollowTargetChanged.Broadcast(PC, Targets[0]);
			}
		}
	}

	// If returning to FreeCam, restore the spectator pawn to the saved position
	if (NewMode == EUWSpectatorMode::FreeCam)
	{
		if (APawn* Pawn = PC->GetPawn())
		{
			Pawn->SetActorTransform(State->FreeCamTransform);
		}
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWSpectatorSubsystem: %s mode changed %d -> %d."),
		*PC->GetName(), static_cast<int32>(OldMode), static_cast<int32>(NewMode));

	OnSpectatorModeChanged.Broadcast(PC, OldMode, NewMode);
}

EUWSpectatorMode UUWSpectatorSubsystem::GetCurrentMode(APlayerController* PC) const
{
	if (!IsValid(PC))
	{
		return EUWSpectatorMode::FreeCam;
	}

	const FUWSpectatorState* State = SpectatorData.Find(PC);
	return State ? State->Mode : EUWSpectatorMode::FreeCam;
}

void UUWSpectatorSubsystem::CycleNextPlayer(APlayerController* PC)
{
	CycleTarget(PC, 1);
}

void UUWSpectatorSubsystem::CyclePrevPlayer(APlayerController* PC)
{
	CycleTarget(PC, -1);
}

void UUWSpectatorSubsystem::SetFollowTarget(APlayerController* PC, APlayerState* Target)
{
	if (!IsValid(PC))
	{
		return;
	}

	FUWSpectatorState* State = SpectatorData.Find(PC);
	if (!State)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWSpectatorSubsystem::SetFollowTarget - %s is not spectating."),
			*PC->GetName());
		return;
	}

	if (State->FollowTarget.Get() == Target)
	{
		return;
	}

	State->FollowTarget = Target;

	UE_LOG(LogUWGameplay, Log, TEXT("UWSpectatorSubsystem: %s now following %s."),
		*PC->GetName(), Target ? *Target->GetPlayerName() : TEXT("None"));

	OnFollowTargetChanged.Broadcast(PC, Target);
}

APlayerState* UUWSpectatorSubsystem::GetFollowTarget(APlayerController* PC) const
{
	if (!IsValid(PC))
	{
		return nullptr;
	}

	const FUWSpectatorState* State = SpectatorData.Find(PC);
	return State ? State->FollowTarget.Get() : nullptr;
}

// ============================================================================
// Replay System
// ============================================================================

bool UUWSpectatorSubsystem::StartRecording(const FUWReplaySettings& Settings)
{
	if (ReplayState == EUWReplayState::Recording)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWSpectatorSubsystem::StartRecording - Already recording."));
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	UGameInstance* GameInstance = World->GetGameInstance();
	if (!GameInstance)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWSpectatorSubsystem::StartRecording - No GameInstance."));
		return false;
	}

	// Determine replay name
	ActiveReplayName = Settings.ReplayName.IsEmpty() ? GenerateReplayName() : Settings.ReplayName;
	const FString FriendlyName = FString::Printf(TEXT("UW Replay - %s"), *ActiveReplayName);

	// Use UE5's built-in replay recording
	GameInstance->StartRecordingReplay(ActiveReplayName, FriendlyName);

	RecordingElapsed = 0.0f;
	SetReplayState(EUWReplayState::Recording);

	UE_LOG(LogUWGameplay, Log, TEXT("UWSpectatorSubsystem: Started recording replay '%s' (max duration: %.0fs)."),
		*ActiveReplayName, Settings.MaxRecordDuration > 0 ? Settings.MaxRecordDuration : ReplaySettings.MaxRecordDuration);

	// Store effective settings for duration tracking
	if (Settings.MaxRecordDuration > 0)
	{
		ReplaySettings.MaxRecordDuration = Settings.MaxRecordDuration;
	}

	return true;
}

FString UUWSpectatorSubsystem::StopRecording()
{
	if (ReplayState != EUWReplayState::Recording)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWSpectatorSubsystem::StopRecording - Not recording."));
		return FString();
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return FString();
	}

	UGameInstance* GameInstance = World->GetGameInstance();
	if (GameInstance)
	{
		GameInstance->StopRecordingReplay();
	}

	const FString CompletedReplayName = ActiveReplayName;
	ActiveReplayName.Empty();
	RecordingElapsed = 0.0f;
	SetReplayState(EUWReplayState::Idle);

	UE_LOG(LogUWGameplay, Log, TEXT("UWSpectatorSubsystem: Stopped recording replay '%s'."), *CompletedReplayName);

	return CompletedReplayName;
}

bool UUWSpectatorSubsystem::IsRecording() const
{
	return ReplayState == EUWReplayState::Recording;
}

bool UUWSpectatorSubsystem::PlayReplay(const FString& ReplayName)
{
	if (ReplayState == EUWReplayState::Recording)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWSpectatorSubsystem::PlayReplay - Cannot play while recording. Stop recording first."));
		return false;
	}

	if (ReplayName.IsEmpty())
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWSpectatorSubsystem::PlayReplay - Empty replay name."));
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	UGameInstance* GameInstance = World->GetGameInstance();
	if (!GameInstance)
	{
		return false;
	}

	// Use UE5's built-in replay playback (this triggers a level travel)
	GameInstance->PlayReplay(ReplayName);

	ActiveReplayName = ReplayName;
	CurrentReplaySpeed = 1.0f;
	SetReplayState(EUWReplayState::Playing);

	UE_LOG(LogUWGameplay, Log, TEXT("UWSpectatorSubsystem: Playing replay '%s'."), *ReplayName);

	return true;
}

void UUWSpectatorSubsystem::StopReplay()
{
	if (ReplayState != EUWReplayState::Playing && ReplayState != EUWReplayState::Paused)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// The DemoNetDriver is destroyed on world teardown; to stop a replay mid-playback
	// we can disconnect the demo net driver
	if (UDemoNetDriver* DemoDriver = World->GetDemoNetDriver())
	{
		DemoDriver->StopDemo();
	}

	ActiveReplayName.Empty();
	SetReplayState(EUWReplayState::Idle);

	UE_LOG(LogUWGameplay, Log, TEXT("UWSpectatorSubsystem: Stopped replay playback."));
}

void UUWSpectatorSubsystem::PauseReplay()
{
	if (ReplayState != EUWReplayState::Playing)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (AWorldSettings* WorldSettings = World->GetWorldSettings())
	{
		// Pause the world to freeze all simulation including DemoNetDriver playback
		WorldSettings->SetPauserPlayerState(World->GetFirstPlayerController() ? World->GetFirstPlayerController()->PlayerState : nullptr);
	}

	SetReplayState(EUWReplayState::Paused);
	UE_LOG(LogUWGameplay, Log, TEXT("UWSpectatorSubsystem: Replay paused."));
}

void UUWSpectatorSubsystem::ResumeReplay()
{
	if (ReplayState != EUWReplayState::Paused)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (AWorldSettings* WorldSettings = World->GetWorldSettings())
	{
		WorldSettings->SetPauserPlayerState(nullptr);
	}

	SetReplayState(EUWReplayState::Playing);
	UE_LOG(LogUWGameplay, Log, TEXT("UWSpectatorSubsystem: Replay resumed."));
}

void UUWSpectatorSubsystem::SetReplaySpeed(float Speed)
{
	// Clamp to reasonable values
	Speed = FMath::Clamp(Speed, 0.25f, 4.0f);
	CurrentReplaySpeed = Speed;

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (World->GetDemoNetDriver())
	{
		UGameplayStatics::SetGlobalTimeDilation(World, Speed);
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWSpectatorSubsystem: Replay speed set to %.2fx."), Speed);
}

float UUWSpectatorSubsystem::GetReplayProgress() const
{
	if (ReplayState != EUWReplayState::Playing && ReplayState != EUWReplayState::Paused)
	{
		return 0.0f;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0f;
	}

	const UDemoNetDriver* DemoDriver = World->GetDemoNetDriver();
	if (!DemoDriver)
	{
		return 0.0f;
	}

	const float TotalTime = DemoDriver->GetDemoTotalTime();
	if (TotalTime <= 0.0f)
	{
		return 0.0f;
	}

	return FMath::Clamp(DemoDriver->GetDemoCurrentTime() / TotalTime, 0.0f, 1.0f);
}

void UUWSpectatorSubsystem::SeekReplay(float TimeInSeconds)
{
	if (ReplayState != EUWReplayState::Playing && ReplayState != EUWReplayState::Paused)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	UDemoNetDriver* DemoDriver = World->GetDemoNetDriver();
	if (!DemoDriver)
	{
		return;
	}

	const float ClampedTime = FMath::Clamp(TimeInSeconds, 0.0f, DemoDriver->GetDemoTotalTime());
	DemoDriver->GotoTimeInSeconds(ClampedTime);

	UE_LOG(LogUWGameplay, Log, TEXT("UWSpectatorSubsystem: Seeking replay to %.2fs."), ClampedTime);
}

// ============================================================================
// Kill Cam
// ============================================================================

void UUWSpectatorSubsystem::TriggerKillCam(APlayerController* Victim, APlayerController* Killer, float Duration)
{
	if (!IsValid(Victim) || !IsValid(Killer))
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWSpectatorSubsystem::TriggerKillCam - Invalid victim or killer."));
		return;
	}

	// If the victim is not spectating yet, put them into spectator mode
	if (!SpectatorData.Contains(Victim))
	{
		EnterSpectatorMode(Victim, EUWSpectatorMode::FollowPlayer);
	}

	FUWSpectatorState* State = SpectatorData.Find(Victim);
	if (!State)
	{
		return;
	}

	// Save current state so we can restore after kill cam
	State->PreKillCamMode = State->Mode;
	State->PreKillCamTarget = State->FollowTarget;

	// Activate kill cam
	State->bInKillCam = true;
	State->KillCamTimer = FMath::Max(Duration, 1.0f);
	State->KillCamKiller = Killer->PlayerState;

	// Switch to orbit view of the killer
	State->Mode = EUWSpectatorMode::OrbitPlayer;
	State->FollowTarget = Killer->PlayerState;

	UE_LOG(LogUWGameplay, Log, TEXT("UWSpectatorSubsystem: Kill cam started for %s (killer: %s, duration: %.1fs)."),
		*Victim->GetName(),
		Killer->PlayerState ? *Killer->PlayerState->GetPlayerName() : TEXT("Unknown"),
		Duration);

	OnKillCamStarted.Broadcast(Victim);
}

// ============================================================================
// Internal - Tick
// ============================================================================

void UUWSpectatorSubsystem::TickKillCams(float DeltaTime)
{
	// Collect PCs whose kill cam has expired (avoid mutating the map while iterating)
	TArray<APlayerController*> ExpiredKillCams;

	for (auto& Pair : SpectatorData)
	{
		APlayerController* PC = Pair.Key;
		FUWSpectatorState& State = Pair.Value;

		if (!State.bInKillCam)
		{
			continue;
		}

		State.KillCamTimer -= DeltaTime;
		if (State.KillCamTimer <= 0.0f)
		{
			ExpiredKillCams.Add(PC);
		}
	}

	for (APlayerController* PC : ExpiredKillCams)
	{
		FUWSpectatorState* State = SpectatorData.Find(PC);
		if (State)
		{
			EndKillCam(PC, *State);
		}
	}
}

void UUWSpectatorSubsystem::EndKillCam(APlayerController* PC, FUWSpectatorState& State)
{
	State.bInKillCam = false;
	State.KillCamTimer = 0.0f;
	State.KillCamKiller.Reset();

	// Restore previous mode and target
	const EUWSpectatorMode OldMode = State.Mode;
	State.Mode = State.PreKillCamMode;
	State.FollowTarget = State.PreKillCamTarget;

	UE_LOG(LogUWGameplay, Log, TEXT("UWSpectatorSubsystem: Kill cam ended for %s, restoring mode %d."),
		*PC->GetName(), static_cast<int32>(State.Mode));

	OnKillCamEnded.Broadcast(PC);

	if (OldMode != State.Mode)
	{
		OnSpectatorModeChanged.Broadcast(PC, OldMode, State.Mode);
	}
}

void UUWSpectatorSubsystem::TickSpectatorCameras(float DeltaTime)
{
	for (auto& Pair : SpectatorData)
	{
		APlayerController* PC = Pair.Key;
		FUWSpectatorState& State = Pair.Value;

		if (!IsValid(PC))
		{
			continue;
		}

		UpdateSpectatorCamera(PC, State, DeltaTime);
	}
}

void UUWSpectatorSubsystem::TickRecording(float DeltaTime)
{
	if (ReplayState != EUWReplayState::Recording)
	{
		return;
	}

	RecordingElapsed += DeltaTime;

	if (ReplaySettings.MaxRecordDuration > 0.0f && RecordingElapsed >= ReplaySettings.MaxRecordDuration)
	{
		UE_LOG(LogUWGameplay, Log, TEXT("UWSpectatorSubsystem: Max recording duration (%.0fs) reached. Stopping."),
			ReplaySettings.MaxRecordDuration);
		StopRecording();
	}
}

void UUWSpectatorSubsystem::UpdateSpectatorCamera(APlayerController* PC, FUWSpectatorState& State, float DeltaTime)
{
	// FreeCam is handled by SpectatorPawn's built-in movement — nothing to do
	if (State.Mode == EUWSpectatorMode::FreeCam)
	{
		return;
	}

	// EventCam and Cinematic are externally driven — nothing to do here
	if (State.Mode == EUWSpectatorMode::EventCam || State.Mode == EUWSpectatorMode::Cinematic)
	{
		return;
	}

	// For follow-based modes, we need a valid target
	APlayerState* TargetPS = State.FollowTarget.Get();
	if (!TargetPS)
	{
		// Target is gone (disconnected or died). Find a new one.
		TArray<APlayerState*> Targets = BuildSpectatableList();
		if (Targets.Num() > 0)
		{
			State.FollowTarget = Targets[0];
			TargetPS = Targets[0];
			OnFollowTargetChanged.Broadcast(PC, TargetPS);
		}
		else
		{
			// No valid targets — fall back to free cam
			if (SpectatorSettings.bAllowFreeCam)
			{
				const EUWSpectatorMode OldMode = State.Mode;
				State.Mode = EUWSpectatorMode::FreeCam;
				OnSpectatorModeChanged.Broadcast(PC, OldMode, EUWSpectatorMode::FreeCam);
			}
			return;
		}
	}

	APawn* TargetPawn = TargetPS->GetPawn();
	if (!TargetPawn)
	{
		return;
	}

	APawn* SpectatorPawn = PC->GetPawn();
	if (!SpectatorPawn)
	{
		return;
	}

	const FVector TargetLocation = TargetPawn->GetActorLocation();
	const FRotator TargetRotation = TargetPawn->GetActorRotation();
	const float BlendAlpha = FMath::Clamp(DeltaTime * SpectatorSettings.CameraTransitionSpeed, 0.0f, 1.0f);

	switch (State.Mode)
	{
	case EUWSpectatorMode::FollowPlayer:
	{
		// Third-person follow: behind and above the target
		const FVector DesiredLocation = TargetLocation
			+ FVector(0.0f, 0.0f, SpectatorSettings.OrbitHeight)
			- TargetPawn->GetActorForwardVector() * SpectatorSettings.OrbitDistance;
		const FRotator DesiredRotation = (TargetLocation - DesiredLocation).Rotation();

		const FVector SmoothedLocation = FMath::Lerp(SpectatorPawn->GetActorLocation(), DesiredLocation, BlendAlpha);
		const FRotator SmoothedRotation = FMath::Lerp(SpectatorPawn->GetActorRotation(), DesiredRotation, BlendAlpha);

		SpectatorPawn->SetActorLocation(SmoothedLocation);
		PC->SetControlRotation(SmoothedRotation);
		break;
	}

	case EUWSpectatorMode::FirstPerson:
	{
		// Snap to the target's eyes
		FVector EyeLocation;
		FRotator EyeRotation;
		TargetPawn->GetActorEyesViewPoint(EyeLocation, EyeRotation);

		SpectatorPawn->SetActorLocation(EyeLocation);
		PC->SetControlRotation(EyeRotation);
		break;
	}

	case EUWSpectatorMode::OrbitPlayer:
	{
		// Rotate around the target at fixed distance/height
		State.OrbitAngle += DeltaTime * 30.0f; // 30 degrees per second
		if (State.OrbitAngle >= 360.0f)
		{
			State.OrbitAngle -= 360.0f;
		}

		const float AngleRad = FMath::DegreesToRadians(State.OrbitAngle);
		const FVector OrbitOffset(
			FMath::Cos(AngleRad) * SpectatorSettings.OrbitDistance,
			FMath::Sin(AngleRad) * SpectatorSettings.OrbitDistance,
			SpectatorSettings.OrbitHeight
		);

		const FVector DesiredLocation = TargetLocation + OrbitOffset;
		const FRotator DesiredRotation = (TargetLocation - DesiredLocation).Rotation();

		const FVector SmoothedLocation = FMath::Lerp(SpectatorPawn->GetActorLocation(), DesiredLocation, BlendAlpha);
		const FRotator SmoothedRotation = FMath::Lerp(SpectatorPawn->GetActorRotation(), DesiredRotation, BlendAlpha);

		SpectatorPawn->SetActorLocation(SmoothedLocation);
		PC->SetControlRotation(SmoothedRotation);
		break;
	}

	default:
		break;
	}
}

// ============================================================================
// Internal - Helpers
// ============================================================================

void UUWSpectatorSubsystem::SetReplayState(EUWReplayState NewState)
{
	if (ReplayState == NewState)
	{
		return;
	}

	ReplayState = NewState;
	OnReplayStateChanged.Broadcast(NewState);
}

TArray<APlayerState*> UUWSpectatorSubsystem::BuildSpectatableList() const
{
	TArray<APlayerState*> Result;

	const UWorld* World = GetWorld();
	if (!World)
	{
		return Result;
	}

	AGameStateBase* GameState = World->GetGameState();
	if (!GameState)
	{
		return Result;
	}

	for (APlayerState* PS : GameState->PlayerArray)
	{
		if (!IsValid(PS))
		{
			continue;
		}

		// Skip spectators (players that are being managed by this subsystem)
		APlayerController* OwnerPC = PS->GetPlayerController();
		if (OwnerPC && SpectatorData.Contains(OwnerPC))
		{
			continue;
		}

		// Skip players without a pawn (dead/not spawned)
		if (!PS->GetPawn())
		{
			continue;
		}

		Result.Add(PS);
	}

	return Result;
}

void UUWSpectatorSubsystem::CycleTarget(APlayerController* PC, int32 Direction)
{
	if (!IsValid(PC))
	{
		return;
	}

	FUWSpectatorState* State = SpectatorData.Find(PC);
	if (!State)
	{
		return;
	}

	TArray<APlayerState*> Targets = BuildSpectatableList();
	if (Targets.Num() == 0)
	{
		return;
	}

	// Find current target's index
	int32 CurrentIndex = INDEX_NONE;
	APlayerState* CurrentTarget = State->FollowTarget.Get();
	if (CurrentTarget)
	{
		CurrentIndex = Targets.IndexOfByKey(CurrentTarget);
	}

	// Calculate next index with wrapping
	int32 NextIndex;
	if (CurrentIndex == INDEX_NONE)
	{
		NextIndex = 0;
	}
	else
	{
		NextIndex = (CurrentIndex + Direction + Targets.Num()) % Targets.Num();
	}

	APlayerState* NewTarget = Targets[NextIndex];
	if (NewTarget != CurrentTarget)
	{
		State->FollowTarget = NewTarget;

		// Auto-switch to FollowPlayer if currently in FreeCam
		if (State->Mode == EUWSpectatorMode::FreeCam)
		{
			const EUWSpectatorMode OldMode = State->Mode;
			State->Mode = EUWSpectatorMode::FollowPlayer;
			OnSpectatorModeChanged.Broadcast(PC, OldMode, EUWSpectatorMode::FollowPlayer);
		}

		UE_LOG(LogUWGameplay, Log, TEXT("UWSpectatorSubsystem: %s cycled target to %s."),
			*PC->GetName(), *NewTarget->GetPlayerName());

		OnFollowTargetChanged.Broadcast(PC, NewTarget);
	}
}

FString UUWSpectatorSubsystem::GenerateReplayName() const
{
	const FDateTime Now = FDateTime::Now();
	return FString::Printf(TEXT("UWReplay_%04d%02d%02d_%02d%02d%02d"),
		Now.GetYear(), Now.GetMonth(), Now.GetDay(),
		Now.GetHour(), Now.GetMinute(), Now.GetSecond());
}
