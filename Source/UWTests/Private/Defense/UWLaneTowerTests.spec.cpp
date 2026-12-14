// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Defense/UWLaneTower.h"
#include "Defense/UWTurretComponent.h"
#include "Interfaces/UWTeamMember.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"
#include "Defense/UWTurretTestDoubles.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWLaneTowerSpec, "UW.Defense.LaneTower",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	UWorld* TestWorld = nullptr;

	template <typename T>
	T* SpawnAt(const FVector& Loc)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return TestWorld->SpawnActor<T>(T::StaticClass(), Loc, FRotator::ZeroRotator, Params);
	}

END_DEFINE_SPEC(FUWLaneTowerSpec)

void FUWLaneTowerSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("LaneTowerTestWorld")));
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

	// Every server-authoritative branch in AUWLaneTower returns early without authority -
	// ApplyDamage hands back 0 and Configure() does not even store the team - so whether a
	// replicated actor spawned into a bare CreateWorld world keeps ROLE_Authority decides
	// whether the rest of this spec measures anything. It is asserted, not assumed.
	Describe(TEXT("the fixture itself"), [this]()
	{
		It(TEXT("spawns an authoritative tower, or nothing below means anything"), [this]()
		{
			AUWLaneTower* Tower = SpawnAt<AUWLaneTower>(FVector::ZeroVector);
			TestNotNull(TEXT("spawned"), Tower);
			if (Tower)
			{
				TestTrue(TEXT("and it has authority"), Tower->HasAuthority());
				TestNotNull(TEXT("and a root component, so it is somewhere"),
					Tower->GetRootComponent());
			}

			ATestDamageableActor* Enemy = SpawnAt<ATestDamageableActor>(FVector(300.f, 0.f, 0.f));
			TestNotNull(TEXT("the double spawned"), Enemy);
			if (Enemy)
			{
				// This is the assertion the root component exists for.
				TestEqual(TEXT("the double is where it was spawned"),
					Enemy->GetActorLocation().X, 300.0, 0.01);
			}
		});
	});

	Describe(TEXT("Damage"), [this]()
	{
		It(TEXT("loses health when damaged via IUWDamageable"), [this]()
		{
			AUWLaneTower* Tower = SpawnAt<AUWLaneTower>(FVector::ZeroVector);
			if (Tower)
			{
				Tower->Health = 600.f;
				FUWDamageContext Ctx;
				Ctx.BaseDamage = 150.f;
				const float Dealt = IUWDamageable::Execute_ApplyDamage(Tower, Ctx);
				TestEqual(TEXT("Dealt 150"), Dealt, 150.f);
				TestEqual(TEXT("Health 450"), Tower->Health, 450.f);
				TestTrue(TEXT("Still alive"), Tower->IsAlive());
			}
		});

		It(TEXT("is destroyed at zero health"), [this]()
		{
			AUWLaneTower* Tower = SpawnAt<AUWLaneTower>(FVector::ZeroVector);
			if (Tower)
			{
				Tower->Health = 100.f;

				// OnTowerDestroyed is a DYNAMIC multicast delegate (no AddLambda); the authoritative,
				// observable effect of death is that the tower Destroy()s itself, so assert invalidity.
				FUWDamageContext Ctx;
				Ctx.BaseDamage = 100.f;
				IUWDamageable::Execute_ApplyDamage(Tower, Ctx);

				TestFalse(TEXT("Tower destroyed (invalid) at zero health"), IsValid(Tower));
			}
		});

		It(TEXT("clamps dealt damage to remaining health"), [this]()
		{
			AUWLaneTower* Tower = SpawnAt<AUWLaneTower>(FVector::ZeroVector);
			if (Tower)
			{
				Tower->Health = 40.f;
				FUWDamageContext Ctx;
				Ctx.BaseDamage = 999.f;
				const float Dealt = IUWDamageable::Execute_ApplyDamage(Tower, Ctx);
				TestEqual(TEXT("Dealt clamped to 40"), Dealt, 40.f);
			}
		});
	});

	Describe(TEXT("Team awareness"), [this]()
	{
		It(TEXT("reports the configured team and friend/foe correctly"), [this]()
		{
			AUWLaneTower* Tower = SpawnAt<AUWLaneTower>(FVector::ZeroVector);
			ATestDamageableActor* Ally = SpawnAt<ATestDamageableActor>(FVector(100.f, 0.f, 0.f));
			ATestDamageableActor* Foe = SpawnAt<ATestDamageableActor>(FVector(200.f, 0.f, 0.f));
			if (Tower && Ally && Foe)
			{
				Tower->TeamId = 2;
				Ally->TeamId = 2;
				Foe->TeamId = 3;

				TestEqual(TEXT("Team id 2"), IUWTeamMember::Execute_GetTeamId(Tower), 2);
				TestTrue(TEXT("Ally is friendly"), IUWTeamMember::Execute_IsFriendly(Tower, Ally));
				TestFalse(TEXT("Foe is not friendly"), IUWTeamMember::Execute_IsFriendly(Tower, Foe));
			}
		});
	});

	Describe(TEXT("End-to-end"), [this]()
	{
		It(TEXT("a team-0 tower's turret damages a team-1 enemy in range"), [this]()
		{
			AUWLaneTower* Tower = SpawnAt<AUWLaneTower>(FVector::ZeroVector);
			ATestDamageableActor* Enemy = SpawnAt<ATestDamageableActor>(FVector(500.f, 0.f, 0.f));
			if (Tower && Tower->Turret && Enemy)
			{
				Tower->TeamId = 0;
				Enemy->TeamId = 1;
				Enemy->Health = 100.f;

				Tower->Turret->Damage = 30.f;
				Tower->Turret->AttackInterval = 1.0f;

				// Turret reads the tower's team via IUWTeamMember -> enemy is hostile.
				Tower->Turret->TickTurret(1.0f);
				TestEqual(TEXT("Enemy took turret damage"), Enemy->Health, 70.f);
			}
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
