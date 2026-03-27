// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWTransitionZone.h"
#include "Components/SphereComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/LevelStreamingDynamic.h"

AUWTransitionZone::AUWTransitionZone()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f; // 4 Hz is sufficient

	PreloadSphere = CreateDefaultSubobject<USphereComponent>(TEXT("PreloadSphere"));
	SetRootComponent(PreloadSphere);
	PreloadSphere->SetSphereRadius(5000.0f);
	PreloadSphere->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	PreloadSphere->SetGenerateOverlapEvents(true);
	PreloadSphere->SetVisibility(false);

	StreamSphere = CreateDefaultSubobject<USphereComponent>(TEXT("StreamSphere"));
	StreamSphere->SetupAttachment(GetRootComponent());
	StreamSphere->SetSphereRadius(1500.0f);
	StreamSphere->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	StreamSphere->SetGenerateOverlapEvents(true);
	StreamSphere->SetVisibility(false);
}

void AUWTransitionZone::BeginPlay()
{
	Super::BeginPlay();

	if (PreloadSphere) PreloadSphere->SetSphereRadius(LevelLink.PreloadDistance);
	if (StreamSphere) StreamSphere->SetSphereRadius(LevelLink.StreamDistance);
}

void AUWTransitionZone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AUWTransitionZone, LevelLink);
}

void AUWTransitionZone::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UpdateTransition(DeltaTime);
}

float AUWTransitionZone::GetClosestPlayerDistance() const
{
	float ClosestDist = MAX_FLT;
	const UWorld* World = GetWorld();
	if (!World) return ClosestDist;

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APlayerController* PC = It->Get())
		{
			if (const APawn* Pawn = PC->GetPawn())
			{
				const float Dist = FVector::Dist(GetActorLocation(), Pawn->GetActorLocation());
				ClosestDist = FMath::Min(ClosestDist, Dist);
			}
		}
	}
	return ClosestDist;
}

void AUWTransitionZone::SetTransitionState(EUWTransitionState NewState)
{
	if (TransitionState == NewState) return;
	const EUWTransitionState OldState = TransitionState;
	TransitionState = NewState;
	OnTransitionStateChanged.Broadcast(OldState, NewState);
}

void AUWTransitionZone::UpdateTransition(float DeltaTime)
{
	const float PlayerDist = GetClosestPlayerDistance();

	switch (TransitionState)
	{
	case EUWTransitionState::Idle:
		if (PlayerDist <= LevelLink.PreloadDistance)
		{
			BeginPreload();
		}
		break;

	case EUWTransitionState::Preloading:
		if (bTargetMounted && PlayerDist <= LevelLink.StreamDistance)
		{
			BeginStreaming();
		}
		else if (PlayerDist > LevelLink.PreloadDistance * 1.1f)
		{
			SetTransitionState(EUWTransitionState::Idle);
		}
		break;

	case EUWTransitionState::Ready:
		if (PlayerDist <= LevelLink.StreamDistance)
		{
			BeginStreaming();
		}
		else if (PlayerDist > LevelLink.PreloadDistance * 1.1f)
		{
			BeginUnloading();
		}
		break;

	case EUWTransitionState::Streaming:
		if (PlayerDist > LevelLink.StreamDistance * 1.5f)
		{
			BeginUnloading();
		}
		break;

	case EUWTransitionState::Unloading:
		if (PlayerDist <= LevelLink.StreamDistance)
		{
			GetWorldTimerManager().ClearTimer(UnloadTimerHandle);
			SetTransitionState(bTargetStreamed ? EUWTransitionState::Streaming : EUWTransitionState::Ready);
		}
		break;
	}
}

bool AUWTransitionZone::TryResolveLevelName()
{
	// If TargetWorldId looks like a UE level path (contains / or .), use it directly.
	// Otherwise, it's a worlds-service slug/ID that requires content delivery.
	if (LevelLink.TargetWorldId.Contains(TEXT("/")) || LevelLink.TargetWorldId.Contains(TEXT(".")))
	{
		ResolvedLevelName = LevelLink.TargetWorldId;
		return true;
	}

	// Not a local level path — would require PAK download from content delivery system
	return false;
}

void AUWTransitionZone::OnLevelLoaded()
{
	bTargetMounted = true;
	LoadProgress = 1.0f;
	SetTransitionState(EUWTransitionState::Ready);

	UE_LOG(LogTemp, Log, TEXT("TransitionZone: Level mounted and ready: %s"), *LevelLink.TargetWorldId);
}

void AUWTransitionZone::BeginPreload()
{
	SetTransitionState(EUWTransitionState::Preloading);
	LoadProgress = 0.0f;

	UE_LOG(LogTemp, Log, TEXT("TransitionZone: Preloading %s"), *LevelLink.TargetWorldId);

	if (TryResolveLevelName())
	{
		// Local UE level — use ULevelStreamingDynamic to async load
		bool bSuccess = false;
		StreamingLevel = ULevelStreamingDynamic::LoadLevelInstance(
			this,
			ResolvedLevelName,
			GetActorLocation() + LevelLink.TargetSpawnTransform.GetLocation(),
			LevelLink.TargetSpawnTransform.GetRotation().Rotator(),
			bSuccess);

		if (bSuccess && StreamingLevel)
		{
			// Start loaded but not visible — we make it visible in BeginStreaming
			StreamingLevel->SetShouldBeVisible(false);
			StreamingLevel->SetShouldBeLoaded(true);

			// Bind completion callback
			StreamingLevel->OnLevelLoaded.AddDynamic(this, &AUWTransitionZone::OnLevelLoaded);

			UE_LOG(LogTemp, Log, TEXT("TransitionZone: Async loading level instance '%s'"), *ResolvedLevelName);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("TransitionZone: Failed to create streaming level for '%s'. "
				"Check that the level path is valid."), *ResolvedLevelName);
			// Fall through to Idle on next tick (distance check will revert)
		}
	}
	else
	{
		// TargetWorldId is a worlds-service slug — full PAK streaming requires content delivery.
		// For now, set mounted after a brief delay to unblock the state machine for testing.
		UE_LOG(LogTemp, Warning, TEXT("TransitionZone: TargetWorldId '%s' is not a local level path. "
			"Full PAK streaming requires the content delivery system. "
			"Setting mounted flag after delay for testing."), *LevelLink.TargetWorldId);

		FTimerHandle PreloadTimerHandle;
		GetWorldTimerManager().SetTimer(
			PreloadTimerHandle,
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				bTargetMounted = true;
				LoadProgress = 1.0f;
				SetTransitionState(EUWTransitionState::Ready);
			}),
			1.0f,
			false);
	}
}

void AUWTransitionZone::BeginStreaming()
{
	if (!bTargetMounted) return;

	SetTransitionState(EUWTransitionState::Streaming);

	// Make the streamed level visible
	if (StreamingLevel)
	{
		StreamingLevel->SetShouldBeVisible(true);
		UE_LOG(LogTemp, Log, TEXT("TransitionZone: Making level visible: %s"), *ResolvedLevelName);
	}

	bTargetStreamed = true;
	UE_LOG(LogTemp, Log, TEXT("TransitionZone: Streaming %s"), *LevelLink.TargetWorldId);

	// Signal connected primitives that level is loaded (e.g., door opens)
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("LevelLoaded"));
	Payload.bBoolValue = true;
	Payload.Value = 1.0f;
	Payload.RelatedActor = this;
	Payload.CustomStrings.Add(FName(TEXT("WorldId")), LevelLink.TargetWorldId);
	SendSignal(FName(TEXT("LevelLoaded")), Payload);
}

void AUWTransitionZone::BeginUnloading()
{
	SetTransitionState(EUWTransitionState::Unloading);

	GetWorldTimerManager().SetTimer(
		UnloadTimerHandle,
		this,
		&AUWTransitionZone::UnloadTarget,
		LevelLink.UnloadDelay,
		false);

	UE_LOG(LogTemp, Log, TEXT("TransitionZone: Will unload %s in %.0fs"),
		*LevelLink.TargetWorldId, LevelLink.UnloadDelay);
}

void AUWTransitionZone::UnloadTarget()
{
	// Signal connected primitives that level is unloading (e.g., door closes)
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("LevelUnloaded"));
	Payload.bBoolValue = false;
	Payload.Value = 0.0f;
	Payload.RelatedActor = this;
	Payload.CustomStrings.Add(FName(TEXT("WorldId")), LevelLink.TargetWorldId);
	SendSignal(FName(TEXT("LevelUnloaded")), Payload);

	// Unload the streamed level
	if (StreamingLevel)
	{
		StreamingLevel->SetShouldBeVisible(false);
		StreamingLevel->SetShouldBeLoaded(false);

		// Remove from world's streaming levels to fully unload
		if (UWorld* World = GetWorld())
		{
			World->RemoveStreamingLevel(StreamingLevel);
			World->FlushLevelStreaming();
		}

		StreamingLevel = nullptr;
		ResolvedLevelName.Empty();

		UE_LOG(LogTemp, Log, TEXT("TransitionZone: Unloaded streaming level for %s"), *LevelLink.TargetWorldId);
	}

	bTargetStreamed = false;
	bTargetMounted = false;
	LoadProgress = 0.0f;
	SetTransitionState(EUWTransitionState::Idle);

	UE_LOG(LogTemp, Log, TEXT("TransitionZone: Unloaded %s"), *LevelLink.TargetWorldId);
}
