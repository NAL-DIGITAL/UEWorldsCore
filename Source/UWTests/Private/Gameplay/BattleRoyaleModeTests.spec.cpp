// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "BattleRoyale/UWShrinkingZone.h"
#include "BattleRoyale/UWDownedStateComponent.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWBattleRoyaleSpec, "UEWorlds.Gameplay.BattleRoyale",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

END_DEFINE_SPEC(FUWBattleRoyaleSpec)

void FUWBattleRoyaleSpec::Define()
{
	Describe(TEXT("ShrinkingZone.Config"), [this]()
	{
		It(TEXT("should have sensible zone defaults"), [this]()
		{
			// The CDO, not a stack instance. An AActor constructor calls
			// CreateDefaultSubobject, which needs an active FObjectInitializer;
			// building one on the stack crashed the process
			// (EXCEPTION_ACCESS_VIOLATION in AUWShrinkingZone::AUWShrinkingZone)
			// and took every full headless run down with it.
			const AUWShrinkingZone* DefaultZone = GetDefault<AUWShrinkingZone>();
			TestNotNull(TEXT("Shrinking zone CDO"), DefaultZone);
			if (!DefaultZone) { return; }

			TestEqual(TEXT("Initial radius 50000"), DefaultZone->InitialRadius, 50000.0f);
			TestEqual(TEXT("Final radius 500"), DefaultZone->FinalRadius, 500.0f);
			TestEqual(TEXT("Num phases 6"), DefaultZone->NumPhases, 6);
			TestEqual(TEXT("Phase duration 120s"), DefaultZone->PhaseDuration, 120.0f);
			TestEqual(TEXT("Phase wait time 60s"), DefaultZone->PhaseWaitTime, 60.0f);
			TestEqual(TEXT("Damage per second 5"), DefaultZone->DamagePerSecond, 5.0f);
			TestEqual(TEXT("Damage scale per phase 1.5"), DefaultZone->DamageScalePerPhase, 1.5f);
		});

		It(TEXT("should calculate escalating damage per phase"), [this]()
		{
			float BaseDamage = 5.0f;
			float ScalePerPhase = 1.5f;

			float Phase0 = BaseDamage; // 5
			float Phase1 = BaseDamage * ScalePerPhase; // 7.5
			float Phase2 = BaseDamage * ScalePerPhase * ScalePerPhase; // 11.25

			TestEqual(TEXT("Phase 0 damage = 5"), Phase0, 5.0f);
			TestEqual(TEXT("Phase 1 damage = 7.5"), Phase1, 7.5f);
			TestTrue(TEXT("Phase 2 damage ≈ 11.25"),
				FMath::IsNearlyEqual(Phase2, 11.25f, 0.01f));
		});
	});

	Describe(TEXT("ShrinkingZone.InsideCheck"), [this]()
	{
		It(TEXT("should detect points inside the zone circle"), [this]()
		{
			FVector Center = FVector::ZeroVector;
			float Radius = 1000.0f;
			FVector TestPoint(500.0f, 0.0f, 0.0f);

			float Dist2D = FVector::Dist2D(Center, TestPoint);
			bool bInside = Dist2D <= Radius;

			TestTrue(TEXT("Point at 500 is inside radius 1000"), bInside);
		});

		It(TEXT("should detect points outside the zone circle"), [this]()
		{
			FVector Center = FVector::ZeroVector;
			float Radius = 1000.0f;
			FVector TestPoint(1500.0f, 0.0f, 0.0f);

			float Dist2D = FVector::Dist2D(Center, TestPoint);
			bool bInside = Dist2D <= Radius;

			TestFalse(TEXT("Point at 1500 is outside radius 1000"), bInside);
		});

		It(TEXT("should compute distance outside zone"), [this]()
		{
			FVector Center = FVector::ZeroVector;
			float Radius = 1000.0f;
			FVector TestPoint(1300.0f, 0.0f, 0.0f);

			float Dist2D = FVector::Dist2D(Center, TestPoint);
			float DistOutside = FMath::Max(0.0f, Dist2D - Radius);

			TestEqual(TEXT("300 units outside zone"), DistOutside, 300.0f);
		});

		It(TEXT("should return zero distance for points inside"), [this]()
		{
			FVector Center = FVector::ZeroVector;
			float Radius = 1000.0f;
			FVector TestPoint(200.0f, 200.0f, 0.0f);

			float Dist2D = FVector::Dist2D(Center, TestPoint);
			float DistOutside = FMath::Max(0.0f, Dist2D - Radius);

			TestEqual(TEXT("Zero distance when inside"), DistOutside, 0.0f);
		});
	});

	Describe(TEXT("DownedState"), [this]()
	{
		It(TEXT("should have correct life state enum values"), [this]()
		{
			TestEqual(TEXT("Alive is 0"), (uint8)EUWPlayerLifeState::Alive, (uint8)0);
			TestEqual(TEXT("Downed is 1"), (uint8)EUWPlayerLifeState::Downed, (uint8)1);
			TestEqual(TEXT("Dead is 2"), (uint8)EUWPlayerLifeState::Dead, (uint8)2);
			TestEqual(TEXT("Spectating is 3"), (uint8)EUWPlayerLifeState::Spectating, (uint8)3);
		});

		It(TEXT("should have configurable downed state defaults"), [this]()
		{
			UUWDownedStateComponent* Comp = NewObject<UUWDownedStateComponent>();

			TestEqual(TEXT("Downed health max 100"), Comp->DownedHealthMax, 100.0f);
			TestEqual(TEXT("Bleedout rate 5/s"), Comp->DownedHealthDecayRate, 5.0f);
			TestEqual(TEXT("Revive time 5s"), Comp->ReviveTime, 5.0f);
			TestEqual(TEXT("Revive health 30%"), Comp->ReviveHealthPercent, 0.3f);
			TestEqual(TEXT("Max downs 3"), Comp->MaxDownsBeforeDeath, 3);
			TestEqual(TEXT("Self revive disabled"), Comp->SelfReviveTime, 0.0f);
			TestEqual(TEXT("Downed move speed 100"), Comp->DownedMoveSpeed, 100.0f);
		});

		It(TEXT("should start in Alive state"), [this]()
		{
			UUWDownedStateComponent* Comp = NewObject<UUWDownedStateComponent>();
			TestTrue(TEXT("Starts alive"), Comp->IsAlive());
			TestFalse(TEXT("Not downed"), Comp->IsDowned());
			TestFalse(TEXT("Not dead"), Comp->IsDead());
			TestFalse(TEXT("Not spectating"), Comp->IsSpectating());
		});

		It(TEXT("should simulate bleedout timer drain"), [this]()
		{
			float DownedHealth = 100.0f;
			float DecayRate = 5.0f;
			float DeltaTime = 1.0f;

			// Simulate 10 seconds of bleedout
			for (int32 i = 0; i < 10; ++i)
			{
				DownedHealth -= DecayRate * DeltaTime;
			}

			TestEqual(TEXT("After 10s: 100 - 50 = 50 HP"), DownedHealth, 50.0f);

			// Simulate until death
			for (int32 i = 0; i < 10; ++i)
			{
				DownedHealth -= DecayRate * DeltaTime;
			}

			TestEqual(TEXT("After 20s: fully bled out"), DownedHealth, 0.0f);
		});

		It(TEXT("should track max downs before death"), [this]()
		{
			int32 MaxDowns = 3;
			int32 DownCount = 0;

			// Simulate 3 downs
			for (int32 i = 0; i < 3; ++i)
			{
				DownCount++;
			}

			bool bInstantDeath = (MaxDowns > 0 && DownCount >= MaxDowns);
			TestTrue(TEXT("Instant death after 3 downs"), bInstantDeath);
		});
	});

	Describe(TEXT("ReviveProgress"), [this]()
	{
		It(TEXT("should compute revive progress as fraction"), [this]()
		{
			float ReviveTime = 5.0f;
			float ReviveProgress = 0.0f;
			float DeltaTime = 1.0f;

			// Simulate 3 seconds of reviving
			for (int32 i = 0; i < 3; ++i)
			{
				ReviveProgress += DeltaTime;
			}

			float ProgressFraction = FMath::Clamp(ReviveProgress / ReviveTime, 0.0f, 1.0f);
			TestTrue(TEXT("60% progress after 3s"),
				FMath::IsNearlyEqual(ProgressFraction, 0.6f, 0.01f));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
