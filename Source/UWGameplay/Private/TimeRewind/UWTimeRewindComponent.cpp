// Copyright NALWorlds Team. All Rights Reserved.

#include "TimeRewind/UWTimeRewindComponent.h"
#include "TimeRewind/UWTimeRewindSubsystem.h"
#include "UWGameplay.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Components/PrimitiveComponent.h"
#include "DrawDebugHelpers.h"

static TAutoConsoleVariable<int32> CVarTimeRewindDebug(
	TEXT("uw.TimeRewind.Debug"),
	0,
	TEXT("Time Rewind debug visualization. 0=off, 1=draw snapshot trail."),
	ECVF_Cheat);

UUWTimeRewindComponent::UUWTimeRewindComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UUWTimeRewindComponent::BeginPlay()
{
	Super::BeginPlay();
	RebuildBuffer();

	if (AActor* Owner = GetOwner())
	{
		CachedRootPrimitive = Cast<UPrimitiveComponent>(Owner->GetRootComponent());
	}

	if (bAutoStartRecording)
	{
		StartRecording();
	}
}

void UUWTimeRewindComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bIsRewinding)
	{
		StopRewind();
	}
	bIsRecording = false;
	Super::EndPlay(EndPlayReason);
}

void UUWTimeRewindComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (bIsRewinding)
	{
		// Step backwards through time.
		RewindRemaining -= DeltaTime;
		const float ElapsedFraction = (RewindTotalDuration > KINDA_SMALL_NUMBER)
			? 1.0f - FMath::Clamp(RewindRemaining / RewindTotalDuration, 0.0f, 1.0f)
			: 1.0f;

		// Target time stepping back from the rewind anchor.
		const FUWRewindSnapshot* AnchorPtr = PeekSnapshot(0);
		if (!AnchorPtr)
		{
			StopRewind();
			return;
		}
		const float AnchorTime = AnchorPtr->Timestamp;

		// History window = full retained duration.
		const float HistoryWindow = Config.HistoryDuration;
		const float TargetTime = AnchorTime - ElapsedFraction * HistoryWindow * Config.RewindSpeed;

		FUWRewindSnapshot Newer, Older;
		float Alpha = 0.0f;
		if (FindStraddlingSnapshots(TargetTime, Newer, Older, Alpha))
		{
			const FUWRewindSnapshot Result = Config.bSmoothRewindLerp
				? InterpolateSnapshot(Alpha, Newer, Older)
				: Newer;
			ApplySnapshot(Result);
		}
		else
		{
			// Walked off the end of history — apply oldest valid snapshot then stop.
			const FUWRewindSnapshot* OldestPtr = PeekSnapshot(NumValidSnapshots - 1);
			if (OldestPtr)
			{
				ApplySnapshot(*OldestPtr);
			}
			StopRewind();
			return;
		}

		if (RewindRemaining <= 0.0f)
		{
			StopRewind();
			return;
		}
	}
	else if (bIsRecording)
	{
		SnapshotAccumulator += DeltaTime;
		while (SnapshotAccumulator >= Config.SnapshotInterval)
		{
			SnapshotAccumulator -= Config.SnapshotInterval;
			const FUWRewindSnapshot Snap = CaptureSnapshot();
			PushSnapshot(Snap);
			OnSnapshotCaptured.Broadcast(Snap);
		}
	}

#if !UE_BUILD_SHIPPING
	if (bEnableDebugDraw || CVarTimeRewindDebug.GetValueOnAnyThread() > 0)
	{
		DrawDebug();
	}
#endif
}

// ─────────────────────────────────────────────────────────────────────────────
// Recording API
// ─────────────────────────────────────────────────────────────────────────────

void UUWTimeRewindComponent::StartRecording()
{
	if (bIsRecording)
	{
		return;
	}
	RebuildBuffer();
	SnapshotAccumulator = 0.0f;
	bIsRecording = true;

	// Capture an initial snapshot immediately so history is never empty.
	const FUWRewindSnapshot Snap = CaptureSnapshot();
	PushSnapshot(Snap);
	OnSnapshotCaptured.Broadcast(Snap);
}

void UUWTimeRewindComponent::StopRecording()
{
	bIsRecording = false;
}

void UUWTimeRewindComponent::StartRewind(float Duration)
{
	if (bIsRewinding || NumValidSnapshots == 0)
	{
		return;
	}
	Duration = FMath::Max(0.01f, Duration);

	bIsRewinding = true;
	RewindTotalDuration = Duration;
	RewindRemaining = Duration;
	RewindFromIndex = (WriteIndex - 1 + SnapshotHistory.Num()) % FMath::Max(1, SnapshotHistory.Num());

	StashPhysics();

	if (UUWTimeRewindSubsystem* Sub = UUWTimeRewindSubsystem::Get(GetWorld()))
	{
		Sub->RegisterRewindingActor(GetOwner());
	}

	OnRewindStarted.Broadcast(Duration);
}

void UUWTimeRewindComponent::StopRewind()
{
	if (!bIsRewinding)
	{
		return;
	}
	bIsRewinding = false;
	RewindRemaining = 0.0f;
	RewindTotalDuration = 0.0f;
	RewindFromIndex = INDEX_NONE;

	UnstashPhysics();

	if (UUWTimeRewindSubsystem* Sub = UUWTimeRewindSubsystem::Get(GetWorld()))
	{
		Sub->UnregisterRewindingActor(GetOwner());
	}

	OnRewindCompleted.Broadcast();
}

void UUWTimeRewindComponent::ClearHistory()
{
	for (FUWRewindSnapshot& S : SnapshotHistory)
	{
		S = FUWRewindSnapshot();
	}
	WriteIndex = 0;
	NumValidSnapshots = 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// Capture / Apply
// ─────────────────────────────────────────────────────────────────────────────

FUWRewindSnapshot UUWTimeRewindComponent::CaptureSnapshot() const
{
	FUWRewindSnapshot S;
	const AActor* Owner = GetOwner();
	const UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return S;
	}

	S.bValid = true;
	S.Timestamp = World->GetTimeSeconds();
	S.Location = Owner->GetActorLocation();
	S.Rotation = Owner->GetActorRotation();

	if (Config.bRecordPhysics)
	{
		if (UPrimitiveComponent* Prim = CachedRootPrimitive.Get())
		{
			S.LinearVelocity = Prim->GetPhysicsLinearVelocity();
			S.AngularVelocity = Prim->GetPhysicsAngularVelocityInDegrees();
		}
		else if (const AActor* O = Owner)
		{
			S.LinearVelocity = O->GetVelocity();
		}
	}

	// Health is captured opportunistically via reflection-less interface.
	// Concrete projects may subclass and override CaptureSnapshot / ApplySnapshot.
	S.Health = 0.0f;

	return S;
}

void UUWTimeRewindComponent::ApplySnapshot(const FUWRewindSnapshot& Snapshot)
{
	if (!Snapshot.bValid)
	{
		return;
	}
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	Owner->SetActorLocationAndRotation(Snapshot.Location, Snapshot.Rotation, false, nullptr, ETeleportType::TeleportPhysics);

	if (Config.bRecordPhysics)
	{
		if (UPrimitiveComponent* Prim = CachedRootPrimitive.Get())
		{
			if (Prim->IsSimulatingPhysics())
			{
				Prim->SetPhysicsLinearVelocity(Snapshot.LinearVelocity);
				Prim->SetPhysicsAngularVelocityInDegrees(Snapshot.AngularVelocity);
			}
		}
	}
}

FUWRewindSnapshot UUWTimeRewindComponent::InterpolateSnapshot(float T, const FUWRewindSnapshot& A, const FUWRewindSnapshot& B)
{
	FUWRewindSnapshot Result;
	if (!A.bValid)
	{
		return B;
	}
	if (!B.bValid)
	{
		return A;
	}
	T = FMath::Clamp(T, 0.0f, 1.0f);

	Result.bValid = true;
	Result.Timestamp = FMath::Lerp(A.Timestamp, B.Timestamp, T);
	Result.Location = FMath::Lerp(A.Location, B.Location, T);
	Result.Rotation = FMath::Lerp(A.Rotation, B.Rotation, T);
	Result.LinearVelocity = FMath::Lerp(A.LinearVelocity, B.LinearVelocity, T);
	Result.AngularVelocity = FMath::Lerp(A.AngularVelocity, B.AngularVelocity, T);
	Result.Health = FMath::Lerp(A.Health, B.Health, T);
	// State flags: take from the closer endpoint.
	Result.StateFlags = (T < 0.5f) ? A.StateFlags : B.StateFlags;
	return Result;
}

// ─────────────────────────────────────────────────────────────────────────────
// Internals
// ─────────────────────────────────────────────────────────────────────────────

void UUWTimeRewindComponent::RebuildBuffer()
{
	const float Interval = FMath::Max(0.01f, Config.SnapshotInterval);
	const float Duration = FMath::Max(0.1f, Config.HistoryDuration);
	const int32 Capacity = FMath::Max(2, FMath::CeilToInt(Duration / Interval) + 1);

	SnapshotHistory.Reset();
	SnapshotHistory.SetNum(Capacity);
	for (FUWRewindSnapshot& S : SnapshotHistory)
	{
		S = FUWRewindSnapshot();
	}
	WriteIndex = 0;
	NumValidSnapshots = 0;
}

void UUWTimeRewindComponent::PushSnapshot(const FUWRewindSnapshot& Snap)
{
	if (SnapshotHistory.Num() == 0)
	{
		RebuildBuffer();
	}
	SnapshotHistory[WriteIndex] = Snap;
	WriteIndex = (WriteIndex + 1) % SnapshotHistory.Num();
	NumValidSnapshots = FMath::Min(NumValidSnapshots + 1, SnapshotHistory.Num());
}

const FUWRewindSnapshot* UUWTimeRewindComponent::PeekSnapshot(int32 StepsBack) const
{
	if (StepsBack < 0 || StepsBack >= NumValidSnapshots || SnapshotHistory.Num() == 0)
	{
		return nullptr;
	}
	const int32 Size = SnapshotHistory.Num();
	const int32 Idx = (WriteIndex - 1 - StepsBack + Size * 2) % Size;
	const FUWRewindSnapshot& S = SnapshotHistory[Idx];
	return S.bValid ? &S : nullptr;
}

FUWRewindSnapshot UUWTimeRewindComponent::GetLatestSnapshot() const
{
	if (const FUWRewindSnapshot* Latest = PeekSnapshot(0))
	{
		return *Latest;
	}
	return FUWRewindSnapshot();
}

bool UUWTimeRewindComponent::FindStraddlingSnapshots(float TargetTime, FUWRewindSnapshot& OutNewer, FUWRewindSnapshot& OutOlder, float& OutAlpha) const
{
	if (NumValidSnapshots < 2)
	{
		// Single snapshot — return it for both ends.
		if (const FUWRewindSnapshot* Only = PeekSnapshot(0))
		{
			OutNewer = OutOlder = *Only;
			OutAlpha = 0.0f;
			return true;
		}
		return false;
	}

	for (int32 i = 0; i < NumValidSnapshots - 1; ++i)
	{
		const FUWRewindSnapshot* Newer = PeekSnapshot(i);
		const FUWRewindSnapshot* Older = PeekSnapshot(i + 1);
		if (!Newer || !Older)
		{
			continue;
		}
		if (TargetTime <= Newer->Timestamp && TargetTime >= Older->Timestamp)
		{
			const float Span = Newer->Timestamp - Older->Timestamp;
			OutAlpha = (Span > KINDA_SMALL_NUMBER)
				? (Newer->Timestamp - TargetTime) / Span
				: 0.0f;
			OutNewer = *Newer;
			OutOlder = *Older;
			return true;
		}
	}
	return false;
}

void UUWTimeRewindComponent::StashPhysics()
{
	if (bPhysicsStashed)
	{
		return;
	}
	if (UPrimitiveComponent* Prim = CachedRootPrimitive.Get())
	{
		bWasSimulatingPhysics = Prim->IsSimulatingPhysics();
		if (bWasSimulatingPhysics)
		{
			Prim->SetSimulatePhysics(false);
		}
		bPhysicsStashed = true;
	}
}

void UUWTimeRewindComponent::UnstashPhysics()
{
	if (!bPhysicsStashed)
	{
		return;
	}
	if (UPrimitiveComponent* Prim = CachedRootPrimitive.Get())
	{
		if (bWasSimulatingPhysics)
		{
			Prim->SetSimulatePhysics(true);
		}
	}
	bWasSimulatingPhysics = false;
	bPhysicsStashed = false;
}

void UUWTimeRewindComponent::DrawDebug() const
{
#if !UE_BUILD_SHIPPING
	const UWorld* World = GetWorld();
	if (!World || NumValidSnapshots < 2)
	{
		return;
	}
	const FColor Color = bIsRewinding ? FColor::Cyan : FColor::Green;
	for (int32 i = 0; i < NumValidSnapshots - 1; ++i)
	{
		const FUWRewindSnapshot* A = PeekSnapshot(i);
		const FUWRewindSnapshot* B = PeekSnapshot(i + 1);
		if (A && B)
		{
			DrawDebugLine(World, A->Location, B->Location, Color, false, 0.0f, 0, 2.0f);
		}
	}
#endif
}
