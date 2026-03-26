// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWTransitionZone.h"
#include "Components/SphereComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"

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

void AUWTransitionZone::BeginPreload()
{
	SetTransitionState(EUWTransitionState::Preloading);
	LoadProgress = 0.0f;

	// STUB:agent — use UWLevelLoader/UWContentCache to async download + mount target PAK
	// UUWLevelService::DownloadLevel(LevelLink.TargetWorldId, OnProgress, OnComplete)
	// OnComplete: bTargetMounted = true; SetTransitionState(Ready);

	UE_LOG(LogTemp, Log, TEXT("TransitionZone: Preloading %s"), *LevelLink.TargetWorldId);
}

void AUWTransitionZone::BeginStreaming()
{
	if (!bTargetMounted) return;

	SetTransitionState(EUWTransitionState::Streaming);

	// STUB:agent — use ULevelStreamingDynamic or UWLevelLoader to stream target level
	// into the current world at the zone's transform + LevelLink.StreamOffset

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

	// STUB:agent — unload the streamed level, unmount PAK if memory pressure
	bTargetStreamed = false;
	bTargetMounted = false;
	LoadProgress = 0.0f;
	SetTransitionState(EUWTransitionState::Idle);

	UE_LOG(LogTemp, Log, TEXT("TransitionZone: Unloaded %s"), *LevelLink.TargetWorldId);
}
