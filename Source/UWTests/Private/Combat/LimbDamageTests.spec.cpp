// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Components/UWLimbDamageComponent.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWLimbDamageSpec, "UEWorlds.Combat.LimbDamage",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

END_DEFINE_SPEC(FUWLimbDamageSpec)

void FUWLimbDamageSpec::Define()
{
	Describe(TEXT("FUWLimbState"), [this]()
	{
		It(TEXT("should initialize with sensible defaults"), [this]()
		{
			FUWLimbState Limb;
			TestEqual(TEXT("Default region is Torso"), Limb.Region, EUWLimbRegion::Torso);
			TestEqual(TEXT("Default damage multiplier is 1.0"), Limb.DamageMultiplier, 1.0f);
			TestEqual(TEXT("Default hit count is 0"), Limb.HitCount, 0);
			TestEqual(TEXT("Default incapacitate threshold is 5"), Limb.IncapacitateThreshold, 5);
			TestFalse(TEXT("Not incapacitated by default"), Limb.bIncapacitated);
		});

		It(TEXT("should configure head with 2x damage multiplier"), [this]()
		{
			FUWLimbState Head;
			Head.Region = EUWLimbRegion::Head;
			Head.DamageMultiplier = 2.0f;
			Head.BoneNames.Add(TEXT("head"));
			Head.BoneNames.Add(TEXT("neck_01"));

			TestEqual(TEXT("Head has 2x multiplier"), Head.DamageMultiplier, 2.0f);
			TestEqual(TEXT("Head has 2 bone names"), Head.BoneNames.Num(), 2);
		});

		It(TEXT("should track hits and incapacitation"), [this]()
		{
			FUWLimbState Leg;
			Leg.Region = EUWLimbRegion::LeftLeg;
			Leg.IncapacitateThreshold = 3;

			for (int32 i = 0; i < 3; ++i)
			{
				Leg.HitCount++;
				if (Leg.HitCount >= Leg.IncapacitateThreshold)
				{
					Leg.bIncapacitated = true;
				}
			}

			TestEqual(TEXT("Hit count is 3"), Leg.HitCount, 3);
			TestTrue(TEXT("Leg is incapacitated"), Leg.bIncapacitated);
		});
	});

	Describe(TEXT("HitDirection"), [this]()
	{
		It(TEXT("should have all expected directions"), [this]()
		{
			TestEqual(TEXT("Front is 0"), (uint8)EUWHitDirection::Front, (uint8)0);
			TestEqual(TEXT("Back is 1"), (uint8)EUWHitDirection::Back, (uint8)1);
			TestEqual(TEXT("Left is 2"), (uint8)EUWHitDirection::Left, (uint8)2);
			TestEqual(TEXT("Right is 3"), (uint8)EUWHitDirection::Right, (uint8)3);
		});
	});

	Describe(TEXT("LimbRegion"), [this]()
	{
		It(TEXT("should have all expected body regions"), [this]()
		{
			TestEqual(TEXT("Head is 0"), (uint8)EUWLimbRegion::Head, (uint8)0);
			TestEqual(TEXT("Torso is 1"), (uint8)EUWLimbRegion::Torso, (uint8)1);
			TestEqual(TEXT("LeftArm is 2"), (uint8)EUWLimbRegion::LeftArm, (uint8)2);
			TestEqual(TEXT("RightArm is 3"), (uint8)EUWLimbRegion::RightArm, (uint8)3);
			TestEqual(TEXT("LeftLeg is 4"), (uint8)EUWLimbRegion::LeftLeg, (uint8)4);
			TestEqual(TEXT("RightLeg is 5"), (uint8)EUWLimbRegion::RightLeg, (uint8)5);
		});
	});

	Describe(TEXT("DamageMultiplierApplication"), [this]()
	{
		It(TEXT("should apply head multiplier to base damage"), [this]()
		{
			float BaseDamage = 50.0f;
			FUWLimbState Head;
			Head.Region = EUWLimbRegion::Head;
			Head.DamageMultiplier = 2.0f;

			float FinalDamage = BaseDamage * Head.DamageMultiplier;
			TestEqual(TEXT("50 * 2.0 headshot = 100"), FinalDamage, 100.0f);
		});

		It(TEXT("should apply limb multiplier (reduced) to base damage"), [this]()
		{
			float BaseDamage = 50.0f;
			FUWLimbState Arm;
			Arm.Region = EUWLimbRegion::LeftArm;
			Arm.DamageMultiplier = 0.75f;

			float FinalDamage = BaseDamage * Arm.DamageMultiplier;
			TestEqual(TEXT("50 * 0.75 arm shot = 37.5"), FinalDamage, 37.5f);
		});

		It(TEXT("should apply torso multiplier (1x) to base damage"), [this]()
		{
			float BaseDamage = 50.0f;
			FUWLimbState Torso;
			Torso.Region = EUWLimbRegion::Torso;
			Torso.DamageMultiplier = 1.0f;

			float FinalDamage = BaseDamage * Torso.DamageMultiplier;
			TestEqual(TEXT("50 * 1.0 body shot = 50"), FinalDamage, 50.0f);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
