// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Defense/UWTurretComponent.h"
#include "Defense/UWLaneTower.h"
#include "Defense/UWTurretTestDoubles.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWTurretSpec, "UW.Defense.Turret",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	UWorld* TestWorld = nullptr;

	template <typename T>
	T* SpawnAt(const FVector& Loc)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return TestWorld->SpawnActor<T>(T::StaticClass(), Loc, FRotator::ZeroRotator, Params);
	}

	/** Team-0 tower at origin, hosting a turret configured for the tests. */
	AUWLaneTower* SpawnTowerTeam0()
	{
		AUWLaneTower* Tower = SpawnAt<AUWLaneTower>(FVector::ZeroVector);
		if (Tower)
		{
			// Set directly: the tower's own replicated member is the source of truth the
			// turret reads back through IUWTeamMember. (Execute_SetTeamId works here too,
			// now that the world is initialised for play - it used to be dropped silently.)
			Tower->TeamId = 0;
		}
		return Tower;
	}

	/** Enemy damageable on a given team at a location. */
	ATestDamageableActor* SpawnEnemy(const FVector& Loc, int32 Team, float Health = 100.f)
	{
		ATestDamageableActor* A = SpawnAt<ATestDamageableActor>(Loc);
		if (A)
		{
			A->TeamId = Team;
			A->Health = Health;
		}
		return A;
	}

END_DEFINE_SPEC(FUWTurretSpec)

void FUWTurretSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("TurretTestWorld")));
		TestNotNull(TEXT("TestWorld created"), TestWorld);

		// A world actors can actually run UFunctions in. AActor::ProcessEvent (Actor.cpp:1513)
		// drops the call on the floor unless World->AreActorsInitialized(), and
		// UWorld::CreateWorld leaves bActorsInitialized false. Dropping it is SILENT: the
		// Execute_ wrapper returns its zero-initialised parameter struct, so every
		// IUWDamageable/IUWTeamMember call through Execute_* answered 0 damage / team 0 /
		// no target. That is why this spec could only ever pass the assertions that expect
		// nothing to happen. The JankYard specs have always done this one line.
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

	Describe(TEXT("AcquireTarget"), [this]()
	{
		It(TEXT("acquires an enemy damageable within AcquireRadius"), [this]()
		{
			AUWLaneTower* Tower = SpawnTowerTeam0();
			ATestDamageableActor* Enemy = SpawnEnemy(FVector(500.f, 0.f, 0.f), 1);
			if (Tower && Tower->Turret && Enemy)
			{
				AActor* Found = Tower->Turret->AcquireTarget();
				TestEqual(TEXT("Enemy acquired"), Found, static_cast<AActor*>(Enemy));
			}
		});

		It(TEXT("returns nullptr when only a friendly (same team) target is present"), [this]()
		{
			AUWLaneTower* Tower = SpawnTowerTeam0();
			ATestDamageableActor* Friendly = SpawnEnemy(FVector(500.f, 0.f, 0.f), 0); // same team as tower
			if (Tower && Tower->Turret && Friendly)
			{
				TestNull(TEXT("No enemy => nullptr"), Tower->Turret->AcquireTarget());
			}
		});

		It(TEXT("ignores a team-aware target that is NOT damageable"), [this]()
		{
			AUWLaneTower* Tower = SpawnTowerTeam0();
			ATestTeamOnlyActor* NonDamageable = SpawnAt<ATestTeamOnlyActor>(FVector(400.f, 0.f, 0.f));
			if (Tower && Tower->Turret && NonDamageable)
			{
				NonDamageable->TeamId = 1; // enemy team, but not IUWDamageable
				TestNull(TEXT("Non-damageable ignored"), Tower->Turret->AcquireTarget());
			}
		});

		It(TEXT("ignores an enemy outside AcquireRadius"), [this]()
		{
			AUWLaneTower* Tower = SpawnTowerTeam0();
			ATestDamageableActor* FarEnemy = SpawnEnemy(FVector(5000.f, 0.f, 0.f), 1);
			if (Tower && Tower->Turret && FarEnemy)
			{
				TestNull(TEXT("Far enemy ignored"), Tower->Turret->AcquireTarget());
			}
		});

		It(TEXT("Priority Nearest picks the closer of two enemies"), [this]()
		{
			AUWLaneTower* Tower = SpawnTowerTeam0();
			ATestDamageableActor* Near = SpawnEnemy(FVector(200.f, 0.f, 0.f), 1);
			ATestDamageableActor* Far = SpawnEnemy(FVector(800.f, 0.f, 0.f), 1);
			if (Tower && Tower->Turret && Near && Far)
			{
				Tower->Turret->Priority = EUWTurretTargetPriority::Nearest;
				TestEqual(TEXT("Nearest chosen"), Tower->Turret->AcquireTarget(), static_cast<AActor*>(Near));
			}
		});

		It(TEXT("Priority Furthest picks the farther of two enemies"), [this]()
		{
			AUWLaneTower* Tower = SpawnTowerTeam0();
			ATestDamageableActor* Near = SpawnEnemy(FVector(200.f, 0.f, 0.f), 1);
			ATestDamageableActor* Far = SpawnEnemy(FVector(800.f, 0.f, 0.f), 1);
			if (Tower && Tower->Turret && Near && Far)
			{
				Tower->Turret->Priority = EUWTurretTargetPriority::Furthest;
				TestEqual(TEXT("Furthest chosen"), Tower->Turret->AcquireTarget(), static_cast<AActor*>(Far));
			}
		});
	});

	Describe(TEXT("TickTurret cadence"), [this]()
	{
		It(TEXT("applies Damage on each AttackInterval tick"), [this]()
		{
			AUWLaneTower* Tower = SpawnTowerTeam0();
			ATestDamageableActor* Enemy = SpawnEnemy(FVector(500.f, 0.f, 0.f), 1, 100.f);
			if (Tower && Tower->Turret && Enemy)
			{
				UUWTurretComponent* Turret = Tower->Turret;
				Turret->Damage = 25.f;
				Turret->AttackInterval = 1.0f;

				Turret->TickTurret(1.0f); // fresh lock resets timer, then +1.0 >= interval => fire
				TestEqual(TEXT("After 1st tick health 75"), Enemy->Health, 75.f);

				Turret->TickTurret(1.0f);
				TestEqual(TEXT("After 2nd tick health 50"), Enemy->Health, 50.f);
			}
		});

		It(TEXT("does not fire before the interval elapses"), [this]()
		{
			AUWLaneTower* Tower = SpawnTowerTeam0();
			ATestDamageableActor* Enemy = SpawnEnemy(FVector(500.f, 0.f, 0.f), 1, 100.f);
			if (Tower && Tower->Turret && Enemy)
			{
				UUWTurretComponent* Turret = Tower->Turret;
				Turret->Damage = 25.f;
				Turret->AttackInterval = 1.0f;

				Turret->TickTurret(0.4f);
				Turret->TickTurret(0.4f); // 0.8 < 1.0 => no shot yet
				TestEqual(TEXT("No damage before interval"), Enemy->Health, 100.f);

				Turret->TickTurret(0.4f); // 1.2 >= 1.0 => fire
				TestEqual(TEXT("Damage after interval"), Enemy->Health, 75.f);
			}
		});
	});

	Describe(TEXT("Sticky target"), [this]()
	{
		It(TEXT("keeps the locked target even when a nearer enemy appears"), [this]()
		{
			AUWLaneTower* Tower = SpawnTowerTeam0();
			ATestDamageableActor* First = SpawnEnemy(FVector(800.f, 0.f, 0.f), 1);
			if (Tower && Tower->Turret && First)
			{
				UUWTurretComponent* Turret = Tower->Turret;
				Turret->bStickyTarget = true;
				Turret->Priority = EUWTurretTargetPriority::Nearest;

				Turret->TickTurret(0.1f); // locks the only enemy (First)
				TestEqual(TEXT("Locked First"), Turret->GetCurrentTarget(), static_cast<AActor*>(First));

				// A nearer enemy appears; sticky must NOT switch.
				ATestDamageableActor* Nearer = SpawnEnemy(FVector(200.f, 0.f, 0.f), 1);
				Turret->TickTurret(0.1f);
				TestEqual(TEXT("Still locked First (sticky)"), Turret->GetCurrentTarget(), static_cast<AActor*>(First));
				(void)Nearer;
			}
		});

		It(TEXT("re-acquires to the nearest when sticky is disabled"), [this]()
		{
			AUWLaneTower* Tower = SpawnTowerTeam0();
			ATestDamageableActor* First = SpawnEnemy(FVector(800.f, 0.f, 0.f), 1);
			if (Tower && Tower->Turret && First)
			{
				UUWTurretComponent* Turret = Tower->Turret;
				Turret->bStickyTarget = false;
				Turret->Priority = EUWTurretTargetPriority::Nearest;

				Turret->TickTurret(0.1f);
				TestEqual(TEXT("Locked First"), Turret->GetCurrentTarget(), static_cast<AActor*>(First));

				ATestDamageableActor* Nearer = SpawnEnemy(FVector(200.f, 0.f, 0.f), 1);
				Turret->TickTurret(0.1f);
				TestEqual(TEXT("Switched to Nearer (non-sticky)"), Turret->GetCurrentTarget(), static_cast<AActor*>(Nearer));
			}
		});
	});

	// AcquireRadius (1200) is deliberately larger than AttackRange (1000), so there is a band
	// where the turret has a target and holds no fire. That is a design choice, not an
	// oversight - a tower that tracks before it shoots. It had no coverage at all, which is
	// how it got reported as a defect; these two tests pin the intended behaviour so the next
	// reader does not have to guess.
	Describe(TEXT("the band between AcquireRadius and AttackRange"), [this]()
	{
		It(TEXT("locks a target it cannot yet shoot, and deals no damage"), [this]()
		{
			AUWLaneTower* Tower = SpawnTowerTeam0();
			// 1100: inside AcquireRadius 1200, outside AttackRange 1000.
			ATestDamageableActor* Enemy = SpawnEnemy(FVector(1100.f, 0.f, 0.f), 1, 100.f);
			if (Tower && Tower->Turret && Enemy)
			{
				UUWTurretComponent* Turret = Tower->Turret;
				Turret->AttackInterval = 1.0f;
				Turret->Damage = 25.f;

				Turret->TickTurret(1.0f);
				TestEqual(TEXT("locked"), Turret->GetCurrentTarget(), static_cast<AActor*>(Enemy));
				TestEqual(TEXT("but untouched"), Enemy->Health, 100.f);

				// And it does not bank charge while waiting - ten intervals' worth of ticks
				// out of range must not buy a free shot the moment the target steps in.
				for (int32 i = 0; i < 10; ++i)
				{
					Turret->TickTurret(1.0f);
				}
				TestEqual(TEXT("still untouched after 10 more seconds"), Enemy->Health, 100.f);
			}
		});

		It(TEXT("fires once the target closes into AttackRange"), [this]()
		{
			AUWLaneTower* Tower = SpawnTowerTeam0();
			ATestDamageableActor* Enemy = SpawnEnemy(FVector(1100.f, 0.f, 0.f), 1, 100.f);
			if (Tower && Tower->Turret && Enemy)
			{
				UUWTurretComponent* Turret = Tower->Turret;
				Turret->AttackInterval = 1.0f;
				Turret->Damage = 25.f;

				Turret->TickTurret(1.0f);          // locked, out of attack range
				Enemy->SetActorLocation(FVector(500.f, 0.f, 0.f));

				Turret->TickTurret(0.5f);
				TestEqual(TEXT("half an interval is not enough"), Enemy->Health, 100.f);

				Turret->TickTurret(0.5f);
				TestEqual(TEXT("a full interval in range fires"), Enemy->Health, 75.f);
			}
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
