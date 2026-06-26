// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "TimeRewind/UWTimeRewindComponent.h"
#include "TimeRewind/UWTimeRewindSubsystem.h"
#include "TimeRewind/UWTimeRewindTypes.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/WorldSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

// =============================================================================
// Test-only access shim: the engine's TickComponent is protected. We use the
// classic "expose-via-derived-pointer" trick with using-declaration to lift
// access for the automation harness only. No reflection needed.
// =============================================================================

class FUWTimeRewindTickAccess : public UUWTimeRewindComponent
{
public:
	using UUWTimeRewindComponent::TickComponent;
};

static void DriveSnapshotTick(UUWTimeRewindComponent* Comp, float DeltaTime)
{
	FActorComponentTickFunction Dummy;
	// Static cast to derived shim is legal — no extra storage, just relaxes
	// access checking via the public using-declaration above.
	static_cast<FUWTimeRewindTickAccess*>(Comp)->TickComponent(
		DeltaTime, LEVELTICK_All, &Dummy);
}

// =============================================================================
// Helpers
// =============================================================================

namespace UWTimeRewindTest
{
	/** Spawn a minimal AActor with a Time Rewind component. */
	static AActor* SpawnRewindableActor(UWorld* World, FVector Location = FVector::ZeroVector)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* A = World->SpawnActor<AActor>(AActor::StaticClass(), Location, FRotator::ZeroRotator, Params);
		if (!A) { return nullptr; }
		UUWTimeRewindComponent* Comp = NewObject<UUWTimeRewindComponent>(A);
		Comp->bAutoStartRecording = false;
		Comp->RegisterComponent();
		return A;
	}

	/** Push N synthetic snapshots into the component via ApplySnapshot + manual recording. */
	static void RecordFakeSnapshots(UUWTimeRewindComponent* Comp, int32 N, float Interval)
	{
		// We can't push directly into the private ring buffer, but StartRecording +
		// repeated tick advances produce snapshots via the public path. TickComponent
		// is protected on the base class, so we use the test-only subclass probe to
		// route into it. The synthetic test UWorld doesn't tick, so we drive the
		// tick by hand.
		Comp->Config.SnapshotInterval = Interval;
		Comp->Config.HistoryDuration  = FMath::Max(0.2f, N * Interval);
		Comp->StartRecording();
		for (int32 i = 0; i < N; ++i)
		{
			if (AActor* Owner = Comp->GetOwner())
			{
				Owner->SetActorLocation(FVector(i * 100.0f, 0.0f, 0.0f));
			}
			DriveSnapshotTick(Comp, Interval + KINDA_SMALL_NUMBER);
		}
	}
}

// =============================================================================
// 1. Ring buffer wrap-around: capacity is bounded and stays sane after overflow
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWTimeRewindRingBufferWrapTest,
	"UWTests.Gameplay.TimeRewind.RingBufferWrap",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWTimeRewindRingBufferWrapTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("World"), World);

	AActor* Actor = UWTimeRewindTest::SpawnRewindableActor(World);
	TestNotNull(TEXT("Actor"), Actor);
	UUWTimeRewindComponent* Comp = Actor->FindComponentByClass<UUWTimeRewindComponent>();
	TestNotNull(TEXT("Comp"), Comp);

	// Buffer capacity = ceil(HistoryDuration / SnapshotInterval).
	// With 1.0s history and 0.1s interval, that's 10 slots.
	Comp->Config.HistoryDuration = 1.0f;
	Comp->Config.SnapshotInterval = 0.1f;
	Comp->StartRecording();

	// Push 50 fake captures — far more than capacity. The ring should never grow.
	UWTimeRewindTest::RecordFakeSnapshots(Comp, 50, 0.1f);

	const int32 Capacity = Comp->GetBufferCapacity();
	const int32 NumValid = Comp->GetSnapshotCount();

	TestTrue(TEXT("Capacity is bounded (<= 20)"), Capacity > 0 && Capacity <= 20);
	TestTrue(TEXT("NumValid never exceeds capacity"), NumValid <= Capacity);
	TestTrue(TEXT("After many pushes NumValid is saturated"), NumValid == Capacity);

	// The latest snapshot should reflect the most recent push (location ~ 49*100).
	const FUWRewindSnapshot Latest = Comp->GetLatestSnapshot();
	TestTrue(TEXT("Latest snapshot is marked valid"), Latest.bValid);
	TestTrue(TEXT("Latest location is near most recent state (>= 4000 cm)"),
		Latest.Location.X >= 4000.0f);

	World->DestroyWorld(false);
	return true;
}

// =============================================================================
// 2. ApplySnapshot restores transform: a captured snapshot reapplied returns
//    the actor to its captured location/rotation.
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWTimeRewindApplySnapshotRestoresTransformTest,
	"UWTests.Gameplay.TimeRewind.ApplySnapshotRestoresTransform",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWTimeRewindApplySnapshotRestoresTransformTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("World"), World);

	AActor* Actor = UWTimeRewindTest::SpawnRewindableActor(World, FVector(0, 0, 0));
	UUWTimeRewindComponent* Comp = Actor->FindComponentByClass<UUWTimeRewindComponent>();

	const FVector Saved(1234.0f, -567.0f, 89.0f);
	const FRotator SavedRot(15.0f, 45.0f, -30.0f);
	Actor->SetActorLocation(Saved);
	Actor->SetActorRotation(SavedRot);

	const FUWRewindSnapshot Snap = Comp->CaptureSnapshot();
	TestEqual(TEXT("Captured location"), Snap.Location, Saved);

	// Move actor away
	Actor->SetActorLocation(FVector(9999.0f, 9999.0f, 9999.0f));
	Actor->SetActorRotation(FRotator::ZeroRotator);

	// Apply the snapshot — actor must snap back.
	Comp->ApplySnapshot(Snap);
	TestEqual(TEXT("Location restored"), Actor->GetActorLocation(), Saved);
	TestTrue(TEXT("Rotation restored (approx)"),
		Actor->GetActorRotation().Equals(SavedRot, 0.01f));

	World->DestroyWorld(false);
	return true;
}

// =============================================================================
// 3. EnterFrozenWorld captures PreviousDilations for each registered actor
//    LeaveFrozenWorld restores them — not 1.0f.
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWTimeRewindFrozenWorldPreservesPreviousDilationsTest,
	"UWTests.Gameplay.TimeRewind.FrozenWorldPreservesPreviousDilations",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWTimeRewindFrozenWorldPreservesPreviousDilationsTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("World"), World);
	UUWTimeRewindSubsystem* Subsys = World->GetSubsystem<UUWTimeRewindSubsystem>();
	TestNotNull(TEXT("Subsystem"), Subsys);

	Subsys->FrozenWorldTimeDilation = 0.1f;
	Subsys->bFreezeWorldDuringRewind = true;

	// Spawn two actors with non-1 custom dilations BEFORE entering frozen world.
	AActor* A1 = UWTimeRewindTest::SpawnRewindableActor(World);
	AActor* A2 = UWTimeRewindTest::SpawnRewindableActor(World);
	A1->CustomTimeDilation = 0.5f; // half-speed buff already active
	A2->CustomTimeDilation = 2.0f; // double-speed buff already active

	// Trigger frozen world by registering them.
	Subsys->RegisterRewindingActor(A1);
	Subsys->RegisterRewindingActor(A2);

	TestTrue(TEXT("World is now rewinding"), Subsys->IsWorldRewinding());

	// While frozen, dilations should have been overridden to the counter-dilation
	// (so the rewinding actors keep moving at real time). They must NOT still be
	// 0.5 / 2.0 — they're overridden to ~1/FrozenWorldTimeDilation, but clamped
	// to [0.01, 10.0].
	TestTrue(TEXT("A1 dilation overridden (not 0.5)"),
		!FMath::IsNearlyEqual(A1->CustomTimeDilation, 0.5f, 0.0001f));
	TestTrue(TEXT("A2 dilation overridden (not 2.0)"),
		!FMath::IsNearlyEqual(A2->CustomTimeDilation, 2.0f, 0.0001f));

	// Now unregister both — frozen world ends and previous dilations restore.
	Subsys->UnregisterRewindingActor(A1);
	Subsys->UnregisterRewindingActor(A2);

	TestFalse(TEXT("World no longer rewinding"), Subsys->IsWorldRewinding());

	// Critical assertion: restored values are the original 0.5 / 2.0, NOT 1.0.
	TestTrue(TEXT("A1 restored to 0.5 (not 1.0)"),
		FMath::IsNearlyEqual(A1->CustomTimeDilation, 0.5f, 0.001f));
	TestTrue(TEXT("A2 restored to 2.0 (not 1.0)"),
		FMath::IsNearlyEqual(A2->CustomTimeDilation, 2.0f, 0.001f));

	World->DestroyWorld(false);
	return true;
}

// =============================================================================
// 4. CounterDilation is clamped: even with absurd FrozenWorldTimeDilation,
//    the per-actor override never blows past 10x.
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWTimeRewindCounterDilationClampedTest,
	"UWTests.Gameplay.TimeRewind.CounterDilationClamped",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWTimeRewindCounterDilationClampedTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	UUWTimeRewindSubsystem* Subsys = World->GetSubsystem<UUWTimeRewindSubsystem>();
	TestNotNull(TEXT("Subsystem"), Subsys);

	// Set frozen dilation so close to zero that the naive 1/x would explode.
	Subsys->FrozenWorldTimeDilation = 0.0001f;
	Subsys->bFreezeWorldDuringRewind = true;

	AActor* A = UWTimeRewindTest::SpawnRewindableActor(World);
	A->CustomTimeDilation = 1.0f;

	Subsys->RegisterRewindingActor(A);
	const float Override = A->CustomTimeDilation;

	TestTrue(TEXT("Counter dilation is finite"), FMath::IsFinite(Override));
	TestTrue(TEXT("Counter dilation clamped to [0.01, 10.0]"),
		Override >= 0.01f - KINDA_SMALL_NUMBER && Override <= 10.0f + KINDA_SMALL_NUMBER);

	Subsys->UnregisterRewindingActor(A);
	World->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
