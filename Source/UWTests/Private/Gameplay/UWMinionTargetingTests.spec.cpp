// Copyright NALWorlds Team. All Rights Reserved.
//
// AUWMinion::SelectTarget had no coverage at all, and it is called once per minion per tick.
// Its old implementation swept TActorIterator<AUWMinion>, which walks EVERY actor in the level
// and type-checks each one - so a 100-creep lane in a 2000-actor level paid 100 x 2000 IsA()
// checks every frame, for a question whose answer involves at most 100 actors. These tests pin
// the selection rules first (so the optimisation cannot change behaviour unnoticed), then
// measure the cost.

#include "Misc/AutomationTest.h"
#include "MOBA/UWMinion.h"
#include "MOBA/UWMOBASubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/PlatformTime.h"

#if WITH_DEV_AUTOMATION_TESTS

DEFINE_LOG_CATEGORY_STATIC(LogUWMinionPerf, Log, All);

BEGIN_DEFINE_SPEC(FUWMinionTargetingSpec, "UEWorlds.Gameplay.MinionTargeting",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	UWorld* TestWorld = nullptr;

	/** A live minion on a team, with BeginPlay actually routed (that is where it registers). */
	AUWMinion* SpawnMinion(const FVector& Loc, int32 Team)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AUWMinion* M = TestWorld->SpawnActor<AUWMinion>(
			AUWMinion::StaticClass(), Loc, FRotator::ZeroRotator, Params);
		if (M)
		{
			M->TeamID = Team;
			M->DispatchBeginPlay();
		}
		return M;
	}

END_DEFINE_SPEC(FUWMinionTargetingSpec)

void FUWMinionTargetingSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("MinionTestWorld")));
		TestNotNull(TEXT("TestWorld created"), TestWorld);

		// Required for anything that routes through a UFunction, and for BeginPlay to be
		// allowed to run at all. See UEWorldsCore/docs/TESTING.md section 2.1.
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

	Describe(TEXT("the live-minion registry"), [this]()
	{
		It(TEXT("holds a minion from BeginPlay until it is destroyed"), [this]()
		{
			UUWMOBASubsystem* MOBA = TestWorld->GetSubsystem<UUWMOBASubsystem>();
			if (!TestNotNull(TEXT("MOBA world subsystem exists"), MOBA))
			{
				return;
			}
			TestEqual(TEXT("empty to begin with"), MOBA->GetLiveMinions().Num(), 0);

			AUWMinion* A = SpawnMinion(FVector::ZeroVector, 0);
			TestEqual(TEXT("one after a spawn"), MOBA->GetLiveMinions().Num(), 1);

			SpawnMinion(FVector(100.f, 0.f, 0.f), 1);
			TestEqual(TEXT("two after a second spawn"), MOBA->GetLiveMinions().Num(), 2);

			if (A)
			{
				A->Destroy();
			}
			// Destroy() routes EndPlay, which is where the entry is dropped.
			TestEqual(TEXT("one again after a destroy"), MOBA->GetLiveMinions().Num(), 1);
		});
	});

	Describe(TEXT("SelectTarget"), [this]()
	{
		It(TEXT("picks the nearest enemy inside DetectionRadius"), [this]()
		{
			AUWMinion* Me = SpawnMinion(FVector::ZeroVector, 0);
			AUWMinion* Near = SpawnMinion(FVector(300.f, 0.f, 0.f), 1);
			AUWMinion* Far = SpawnMinion(FVector(700.f, 0.f, 0.f), 1);
			if (Me && Near && Far)
			{
				TestEqual(TEXT("nearest enemy chosen"), Me->SelectTarget(), static_cast<AActor*>(Near));
			}
		});

		It(TEXT("ignores minions on its own team"), [this]()
		{
			AUWMinion* Me = SpawnMinion(FVector::ZeroVector, 0);
			AUWMinion* Friend = SpawnMinion(FVector(200.f, 0.f, 0.f), 0);
			AUWMinion* Enemy = SpawnMinion(FVector(600.f, 0.f, 0.f), 1);
			if (Me && Friend && Enemy)
			{
				TestEqual(TEXT("the enemy, not the closer friend"),
					Me->SelectTarget(), static_cast<AActor*>(Enemy));
			}
		});

		It(TEXT("ignores a dead enemy"), [this]()
		{
			AUWMinion* Me = SpawnMinion(FVector::ZeroVector, 0);
			AUWMinion* Corpse = SpawnMinion(FVector(200.f, 0.f, 0.f), 1);
			AUWMinion* Live = SpawnMinion(FVector(600.f, 0.f, 0.f), 1);
			if (Me && Corpse && Live)
			{
				Corpse->Die(Me);
				TestEqual(TEXT("the live one, not the corpse"),
					Me->SelectTarget(), static_cast<AActor*>(Live));
			}
		});

		It(TEXT("ignores an enemy beyond DetectionRadius"), [this]()
		{
			AUWMinion* Me = SpawnMinion(FVector::ZeroVector, 0);
			AUWMinion* TooFar = SpawnMinion(FVector(5000.f, 0.f, 0.f), 1);
			if (Me && TooFar)
			{
				// DetectionRadius defaults to 800; nothing is in range and nothing was ever
				// locked, so the sticky fallback has nothing to return either.
				TestNull(TEXT("no target"), Me->SelectTarget());
			}
		});

		// NOTE on the three tests below: SelectTarget does not store its own answer - Tick
		// does (`CurrentTarget = SelectTarget()`), and the sticky fallback reads that member.
		// So a lock has to be established through Tick; calling SelectTarget twice by hand
		// would leave CurrentTarget null and quietly test nothing. (It did, first time round.)
		It(TEXT("keeps the previous target when it walks out of detection range"), [this]()
		{
			AUWMinion* Me = SpawnMinion(FVector::ZeroVector, 0);
			AUWMinion* Enemy = SpawnMinion(FVector(300.f, 0.f, 0.f), 1);
			if (Me && Enemy)
			{
				Me->Tick(0.016f); // locks Enemy into CurrentTarget
				TestEqual(TEXT("locked"), Me->SelectTarget(), static_cast<AActor*>(Enemy));

				// The documented behaviour is to stick to the last target rather than go
				// idle, so a creep that chased someone does not stop dead the moment they
				// step a centimetre outside the radius.
				Enemy->SetActorLocation(FVector(5000.f, 0.f, 0.f));
				TestEqual(TEXT("still the same target"),
					Me->SelectTarget(), static_cast<AActor*>(Enemy));
			}
		});

		It(TEXT("drops a sticky target that has died"), [this]()
		{
			AUWMinion* Me = SpawnMinion(FVector::ZeroVector, 0);
			AUWMinion* Enemy = SpawnMinion(FVector(300.f, 0.f, 0.f), 1);
			if (Me && Enemy)
			{
				Me->Tick(0.016f);
				Enemy->Die(Me);

				// A corpse is not a target. Before the fix the sticky branch returned
				// CurrentTarget unconditionally, so the creep kept swinging at it.
				TestNull(TEXT("no target"), Me->SelectTarget());
			}
		});

		It(TEXT("drops a sticky target that has been destroyed"), [this]()
		{
			AUWMinion* Me = SpawnMinion(FVector::ZeroVector, 0);
			AUWMinion* Enemy = SpawnMinion(FVector(300.f, 0.f, 0.f), 1);
			if (Me && Enemy)
			{
				Me->Tick(0.016f);
				Enemy->Destroy();

				// Destroy() does not clear the UPROPERTY pointing at it - that happens at the
				// next GC - so this is specifically the "valid-looking garbage" case.
				TestNull(TEXT("no target"), Me->SelectTarget());
			}
		});
	});

	// A measurement, not a gate - the number in the log is the point, and the bound is loose
	// enough never to flake. 100 creeps in a lane is an ordinary MOBA wave count.
	It(TEXT("Perf: SelectTarget over 100 creeps in a 2000-actor level"), [this]()
	{
		constexpr int32 NumCreeps = 100;
		constexpr int32 NumBystanders = 1900;

		AUWMinion* Me = SpawnMinion(FVector::ZeroVector, 0);
		if (!Me)
		{
			return;
		}

		// Half the lane is hostile and spread across and beyond the detect radius.
		for (int32 i = 1; i < NumCreeps; ++i)
		{
			const float X = 200.f + static_cast<float>(i) * 25.f;
			SpawnMinion(FVector(X, 0.f, 0.f), (i % 2) ? 1 : 0);
		}

		// Bystanders: the actors the old TActorIterator had to walk and type-check.
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		for (int32 i = 0; i < NumBystanders; ++i)
		{
			TestWorld->SpawnActor<AActor>(AActor::StaticClass(),
				FVector(static_cast<float>(i) * 10.f, 500.f, 0.f), FRotator::ZeroRotator, Params);
		}

		Me->SelectTarget(); // warm up

		constexpr int32 Iterations = 200;
		const double Start = FPlatformTime::Seconds();
		for (int32 i = 0; i < Iterations; ++i)
		{
			Me->SelectTarget();
		}
		const double Elapsed = FPlatformTime::Seconds() - Start;
		const double MsPerCall = (Elapsed * 1000.0) / static_cast<double>(Iterations);

		UE_LOG(LogUWMinionPerf, Log,
			TEXT("SelectTarget: %.3f ms/call with %d creeps in a %d-actor level "
			     "(%d iterations, %.1f ms total; x%d creeps = %.2f ms/frame)"),
			MsPerCall, NumCreeps, NumCreeps + NumBystanders, Iterations, Elapsed * 1000.0,
			NumCreeps, MsPerCall * NumCreeps);

		// Every creep runs this every frame, so the per-call budget is the frame budget
		// divided by the creep count: 16 ms / 100 = 0.16 ms. 1 ms/call is 6x over that and
		// therefore unambiguously a structural regression rather than measurement noise.
		TestTrue(FString::Printf(TEXT("SelectTarget stays under 1 ms/call (was %.3f)"), MsPerCall),
			MsPerCall < 1.0);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
