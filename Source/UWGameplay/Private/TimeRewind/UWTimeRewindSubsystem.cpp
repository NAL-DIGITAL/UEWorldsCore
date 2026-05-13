// Copyright NALWorlds Team. All Rights Reserved.

#include "TimeRewind/UWTimeRewindSubsystem.h"
#include "TimeRewind/UWTimeRewindComponent.h"
#include "UWGameplay.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/WorldSettings.h"
#include "EngineUtils.h"

// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UUWTimeRewindSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogUWGameplay, Log, TEXT("UWTimeRewindSubsystem initialized"));
}

void UUWTimeRewindSubsystem::Deinitialize()
{
	if (bIsWorldRewinding)
	{
		LeaveFrozenWorld();
	}
	RewindingActors.Empty();
	Super::Deinitialize();
}

bool UUWTimeRewindSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

UUWTimeRewindSubsystem* UUWTimeRewindSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	const UWorld* World = WorldContext->GetWorld();
	return World ? World->GetSubsystem<UUWTimeRewindSubsystem>() : nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// Tracking
// ─────────────────────────────────────────────────────────────────────────────

void UUWTimeRewindSubsystem::RegisterRewindingActor(AActor* Actor)
{
	if (!Actor)
	{
		return;
	}
	const bool bWasEmpty = (RewindingActors.Num() == 0);
	RewindingActors.Add(TWeakObjectPtr<AActor>(Actor));

	if (bWasEmpty && bFreezeWorldDuringRewind)
	{
		EnterFrozenWorld();
	}
}

void UUWTimeRewindSubsystem::UnregisterRewindingActor(AActor* Actor)
{
	if (!Actor)
	{
		return;
	}
	RewindingActors.Remove(TWeakObjectPtr<AActor>(Actor));

	// Also drop any stale entries.
	for (auto It = RewindingActors.CreateIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			It.RemoveCurrent();
		}
	}

	if (RewindingActors.Num() == 0 && bIsWorldRewinding)
	{
		LeaveFrozenWorld();
	}
}

// ─────────────────────────────────────────────────────────────────────────────
// Trigger API
// ─────────────────────────────────────────────────────────────────────────────

int32 UUWTimeRewindSubsystem::StartWorldRewind(float Duration, FVector EpicenterPos, float Radius)
{
	UWorld* World = GetWorld();
	if (!World || Duration <= 0.0f)
	{
		return 0;
	}

	const float RadiusSq = Radius * Radius;
	int32 Affected = 0;

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!IsValid(Actor))
		{
			continue;
		}
		// Radius 0 / negative = unlimited.
		if (Radius > 0.0f)
		{
			const float DistSq = FVector::DistSquared(Actor->GetActorLocation(), EpicenterPos);
			if (DistSq > RadiusSq)
			{
				continue;
			}
		}
		if (UUWTimeRewindComponent* Comp = Actor->FindComponentByClass<UUWTimeRewindComponent>())
		{
			Comp->StartRewind(Duration);
			++Affected;
		}
	}

	if (Affected > 0)
	{
		OnWorldRewindStarted.Broadcast(Duration, EpicenterPos);
	}
	return Affected;
}

void UUWTimeRewindSubsystem::StopAllRewinds()
{
	TArray<TWeakObjectPtr<AActor>> Snapshot = RewindingActors.Array();
	for (const TWeakObjectPtr<AActor>& WeakActor : Snapshot)
	{
		if (AActor* Actor = WeakActor.Get())
		{
			if (UUWTimeRewindComponent* Comp = Actor->FindComponentByClass<UUWTimeRewindComponent>())
			{
				Comp->StopRewind();
			}
		}
	}
	RewindingActors.Empty();
	if (bIsWorldRewinding)
	{
		LeaveFrozenWorld();
	}
}

// ─────────────────────────────────────────────────────────────────────────────
// Frozen-world helpers
// ─────────────────────────────────────────────────────────────────────────────

void UUWTimeRewindSubsystem::EnterFrozenWorld()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	AWorldSettings* Settings = World->GetWorldSettings();
	if (!Settings)
	{
		return;
	}

	CachedWorldDilation = Settings->TimeDilation;
	Settings->SetTimeDilation(FrozenWorldTimeDilation);

	// Counteract dilation on each rewinding actor so they keep moving at real time.
	for (const TWeakObjectPtr<AActor>& WeakActor : RewindingActors)
	{
		if (AActor* Actor = WeakActor.Get())
		{
			const float Counter = (FrozenWorldTimeDilation > KINDA_SMALL_NUMBER)
				? 1.0f / FrozenWorldTimeDilation
				: 1000.0f;
			Actor->CustomTimeDilation = Counter;
		}
	}

	bIsWorldRewinding = true;
}

void UUWTimeRewindSubsystem::LeaveFrozenWorld()
{
	UWorld* World = GetWorld();
	if (World)
	{
		if (AWorldSettings* Settings = World->GetWorldSettings())
		{
			Settings->SetTimeDilation(CachedWorldDilation);
		}
	}

	// Restore CustomTimeDilation on any still-living actors that were modified.
	for (const TWeakObjectPtr<AActor>& WeakActor : RewindingActors)
	{
		if (AActor* Actor = WeakActor.Get())
		{
			Actor->CustomTimeDilation = 1.0f;
		}
	}

	bIsWorldRewinding = false;
	OnWorldRewindEnded.Broadcast();
}
