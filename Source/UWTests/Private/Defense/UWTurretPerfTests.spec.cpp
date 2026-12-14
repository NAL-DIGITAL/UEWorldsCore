// Copyright NALWorlds Team. All Rights Reserved.
//
// A measurement, not a gate. UUWTurretComponent::AcquireTarget walks EVERY actor in the world
// on every call, and a call happens per turret per tick whenever the turret has no sticky
// target it can still shoot. The cost per candidate is what matters: an interface query plus
// IUWTeamMember::Execute_GetTeamId, which is a UFunction dispatch through ProcessEvent, not a
// member read. So the loop's ordering decides whether a 2000-actor level pays 2000 ProcessEvent
// calls per turret per tick or only pays them for the handful of actors standing close enough
// to matter.
//
// This spec builds a deliberately hostile scene and reports ms per AcquireTarget call. The
// assertion is loose on purpose - wall-clock in an automation run is noisy and a tight bound
// would flake - it exists only to catch a catastrophic regression. The NUMBER in the log is the
// point; see docs/TESTING.md on perf expectations.

#include "Misc/AutomationTest.h"
#include "Defense/UWTurretComponent.h"
#include "Defense/UWLaneTower.h"
#include "Defense/UWTurretTestDoubles.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"

#if WITH_DEV_AUTOMATION_TESTS

DEFINE_LOG_CATEGORY_STATIC(LogUWTurretPerf, Log, All);

BEGIN_DEFINE_SPEC(FUWTurretPerfSpec, "UW.Defense.Turret.Perf",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::PerfFilter)

	UWorld* TestWorld = nullptr;

	template <typename T>
	T* SpawnAt(const FVector& Loc)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return TestWorld->SpawnActor<T>(T::StaticClass(), Loc, FRotator::ZeroRotator, Params);
	}

END_DEFINE_SPEC(FUWTurretPerfSpec)

void FUWTurretPerfSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("TurretPerfWorld")));
		// Without this, every Execute_* call is silently dropped and the measurement would be
		// of a loop that does no work at all. See docs/TESTING.md section 2.1.
		TestWorld->InitializeActorsForPlay(FURL());
	});

	AfterEach([this]()
	{
		if (TestWorld)
		{
			TestWorld->DestroyWorld(false);
			TestWorld = nullptr;
		}
	});

	It(TEXT("acquires a target in a 2000-actor world without walking off a cliff"), [this]()
	{
		AUWLaneTower* Tower = SpawnAt<AUWLaneTower>(FVector::ZeroVector);
		if (!Tower || !Tower->Turret)
		{
			return;
		}
		Tower->TeamId = 0;

		// 1960 enemies far outside AcquireRadius (1200) - the case the loop must reject cheaply.
		constexpr int32 NumFar = 1960;
		for (int32 i = 0; i < NumFar; ++i)
		{
			const float X = 20000.f + static_cast<float>(i) * 10.f;
			if (ATestDamageableActor* Far = SpawnAt<ATestDamageableActor>(FVector(X, 0.f, 0.f)))
			{
				Far->TeamId = 1;
			}
		}

		// 40 real candidates in range, so the loop still has to do its actual job.
		ATestDamageableActor* Nearest = nullptr;
		for (int32 i = 0; i < 40; ++i)
		{
			const float X = 1000.f - static_cast<float>(i) * 20.f;
			if (ATestDamageableActor* Near = SpawnAt<ATestDamageableActor>(FVector(X, 0.f, 0.f)))
			{
				Near->TeamId = 1;
				Nearest = Near; // the last one spawned is the closest
			}
		}

		UUWTurretComponent* Turret = Tower->Turret;
		Turret->Priority = EUWTurretTargetPriority::Nearest;

		// Warm up once so first-call costs (interface lookups, actor list layout) are not counted.
		AActor* Found = Turret->AcquireTarget();
		TestEqual(TEXT("picks the nearest enemy"), Found, static_cast<AActor*>(Nearest));

		constexpr int32 Iterations = 200;
		const double Start = FPlatformTime::Seconds();
		for (int32 i = 0; i < Iterations; ++i)
		{
			Found = Turret->AcquireTarget();
		}
		const double Elapsed = FPlatformTime::Seconds() - Start;
		const double MsPerCall = (Elapsed * 1000.0) / static_cast<double>(Iterations);

		UE_LOG(LogUWTurretPerf, Log,
			TEXT("AcquireTarget: %.3f ms/call over %d actors (%d iterations, %.1f ms total)"),
			MsPerCall, NumFar + 41, Iterations, Elapsed * 1000.0);

		// Loose by design: 20 turrets at 60 Hz would need ~0.8 ms/call to fit a whole frame
		// budget, so anything above 5 ms/call is a structural regression, not noise.
		TestTrue(FString::Printf(TEXT("AcquireTarget stays under 5 ms/call (was %.3f)"), MsPerCall),
			MsPerCall < 5.0);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
