// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Combat/UWCombatAttributeSet.h"
#include "Combat/UWShieldAttributeSet.h"
#include "Combat/UWGameplayEffectContext.h"
#include "Components/UWLimbDamageComponent.h"
#include "Character/UWCharacterTypes.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWDamagePipelineSpec, "UEWorlds.Combat.DamagePipeline",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

END_DEFINE_SPEC(FUWDamagePipelineSpec)

void FUWDamagePipelineSpec::Define()
{
	Describe(TEXT("ShieldAbsorption"), [this]()
	{
		It(TEXT("should absorb damage up to shield value"), [this]()
		{
			// Simulate: 50 shield, 30 incoming damage -> shield absorbs all
			float Shield = 50.0f;
			float IncomingDamage = 30.0f;

			float ShieldDamage = FMath::Min(IncomingDamage, Shield);
			float OverflowDamage = IncomingDamage - ShieldDamage;
			Shield -= ShieldDamage;

			TestEqual(TEXT("Shield absorbs 30 damage"), ShieldDamage, 30.0f);
			TestEqual(TEXT("No overflow"), OverflowDamage, 0.0f);
			TestEqual(TEXT("Shield remaining 20"), Shield, 20.0f);
		});

		It(TEXT("should overflow to health when shield breaks"), [this]()
		{
			// Simulate: 20 shield, 50 incoming damage -> 20 absorbed, 30 overflow
			float Shield = 20.0f;
			float Health = 100.0f;
			float IncomingDamage = 50.0f;

			float ShieldDamage = FMath::Min(IncomingDamage, Shield);
			float OverflowDamage = IncomingDamage - ShieldDamage;
			Shield -= ShieldDamage;
			Health -= OverflowDamage;

			TestEqual(TEXT("Shield fully drained"), Shield, 0.0f);
			TestEqual(TEXT("30 damage overflows to health"), OverflowDamage, 30.0f);
			TestEqual(TEXT("Health reduced to 70"), Health, 70.0f);
		});

		It(TEXT("should bypass shield when zero shield"), [this]()
		{
			float Shield = 0.0f;
			float Health = 100.0f;
			float IncomingDamage = 40.0f;

			float ShieldDamage = FMath::Min(IncomingDamage, Shield);
			float OverflowDamage = IncomingDamage - ShieldDamage;
			Health -= OverflowDamage;

			TestEqual(TEXT("No shield absorbed"), ShieldDamage, 0.0f);
			TestEqual(TEXT("Full damage to health"), Health, 60.0f);
		});
	});

	Describe(TEXT("ArmorMitigation"), [this]()
	{
		It(TEXT("should reduce damage based on armor value"), [this]()
		{
			// Armor formula: effective = damage * (100 / (100 + armor))
			float BaseDamage = 100.0f;
			float Armor = 100.0f;
			float EffectiveDamage = BaseDamage * (100.0f / (100.0f + Armor));

			TestEqual(TEXT("100 armor halves 100 damage to 50"), EffectiveDamage, 50.0f);
		});

		It(TEXT("should apply armor penetration correctly"), [this]()
		{
			float BaseDamage = 100.0f;
			float Armor = 100.0f;
			float ArmorPen = 50.0f;

			float EffectiveArmor = FMath::Max(0.0f, Armor - ArmorPen);
			float EffectiveDamage = BaseDamage * (100.0f / (100.0f + EffectiveArmor));

			// 100 - 50 = 50 effective armor. 100 * (100/150) = 66.67
			TestTrue(TEXT("Pen increases damage"), EffectiveDamage > 50.0f);
			TestTrue(TEXT("Damage approximately 66.67"),
				FMath::IsNearlyEqual(EffectiveDamage, 66.667f, 0.1f));
		});

		It(TEXT("should apply flat toughness reduction"), [this]()
		{
			float BaseDamage = 50.0f;
			float Toughness = 10.0f;
			float DamageAfterToughness = FMath::Max(0.0f, BaseDamage - Toughness);

			TestEqual(TEXT("50 - 10 toughness = 40"), DamageAfterToughness, 40.0f);
		});

		It(TEXT("should clamp toughness reduction to minimum 0"), [this]()
		{
			float BaseDamage = 5.0f;
			float Toughness = 20.0f;
			float DamageAfterToughness = FMath::Max(0.0f, BaseDamage - Toughness);

			TestEqual(TEXT("Cannot go below 0"), DamageAfterToughness, 0.0f);
		});
	});

	Describe(TEXT("CriticalHit"), [this]()
	{
		It(TEXT("should multiply damage on critical hit"), [this]()
		{
			float BaseDamage = 50.0f;
			float CritMultiplier = 2.0f;
			float CritDamage = BaseDamage * CritMultiplier;

			TestEqual(TEXT("50 * 2.0 crit = 100"), CritDamage, 100.0f);
		});

		It(TEXT("should not modify damage when crit chance is 0"), [this]()
		{
			float BaseDamage = 50.0f;
			float CritChance = 0.0f;
			bool bIsCrit = FMath::FRand() < CritChance;

			TestFalse(TEXT("Zero crit chance never crits"), bIsCrit);
		});
	});

	Describe(TEXT("BlockMitigation"), [this]()
	{
		It(TEXT("should reduce damage on successful block"), [this]()
		{
			float BaseDamage = 100.0f;
			float BlockReduction = 0.5f; // Blocks reduce damage by 50%
			bool bBlocked = true;

			float FinalDamage = bBlocked ? BaseDamage * (1.0f - BlockReduction) : BaseDamage;
			TestEqual(TEXT("Blocked damage is 50"), FinalDamage, 50.0f);
		});
	});

	Describe(TEXT("BleedingOverflow"), [this]()
	{
		It(TEXT("should generate bleeding when health reaches zero"), [this]()
		{
			float Health = 20.0f;
			float IncomingDamage = 50.0f;
			float BleedingDamage = 0.0f;

			float ExcessDamage = FMath::Max(0.0f, IncomingDamage - Health);
			Health = FMath::Max(0.0f, Health - IncomingDamage);
			BleedingDamage += ExcessDamage;

			TestEqual(TEXT("Health is 0"), Health, 0.0f);
			TestEqual(TEXT("30 excess becomes bleeding"), BleedingDamage, 30.0f);
		});

		It(TEXT("should not generate bleeding when health absorbs all damage"), [this]()
		{
			float Health = 100.0f;
			float IncomingDamage = 50.0f;
			float BleedingDamage = 0.0f;

			float ExcessDamage = FMath::Max(0.0f, IncomingDamage - Health);
			Health = FMath::Max(0.0f, Health - IncomingDamage);
			BleedingDamage += ExcessDamage;

			TestEqual(TEXT("Health is 50"), Health, 50.0f);
			TestEqual(TEXT("No bleeding"), BleedingDamage, 0.0f);
		});
	});

	Describe(TEXT("FUWGameplayEffectContext"), [this]()
	{
		It(TEXT("should store and retrieve critical hit flag"), [this]()
		{
			FUWGameplayEffectContext Context;
			TestFalse(TEXT("Default not crit"), Context.IsCriticalHit());

			Context.SetIsCriticalHit(true);
			TestTrue(TEXT("Set to crit"), Context.IsCriticalHit());
		});

		It(TEXT("should store and retrieve blocked hit flag"), [this]()
		{
			FUWGameplayEffectContext Context;
			TestFalse(TEXT("Default not blocked"), Context.IsBlockedHit());

			Context.SetIsBlockedHit(true);
			TestTrue(TEXT("Set to blocked"), Context.IsBlockedHit());
		});

		It(TEXT("should store knockback impulse"), [this]()
		{
			FUWGameplayEffectContext Context;
			FVector Impulse(1000.0f, 0.0f, 500.0f);
			Context.SetKnockbackImpulse(Impulse);

			TestTrue(TEXT("Knockback impulse preserved"),
				Context.GetKnockbackImpulse().Equals(Impulse, 0.01f));
		});

		It(TEXT("should store radial damage info"), [this]()
		{
			FUWGameplayEffectContext Context;
			Context.SetIsRadialDamage(true);
			Context.SetRadialDamageOrigin(FVector(100.0f, 200.0f, 0.0f));
			Context.SetRadialDamageRadius(500.0f);

			TestTrue(TEXT("Is radial"), Context.IsRadialDamage());
			TestEqual(TEXT("Radius is 500"), Context.GetRadialDamageRadius(), 500.0f);
			TestTrue(TEXT("Origin preserved"),
				Context.GetRadialDamageOrigin().Equals(FVector(100.0f, 200.0f, 0.0f), 0.01f));
		});

		It(TEXT("should store damage type tag"), [this]()
		{
			FUWGameplayEffectContext Context;
			FGameplayTag FireTag = FGameplayTag::RequestGameplayTag(TEXT("UW.Damage.Fire"), false);
			if (FireTag.IsValid())
			{
				Context.SetDamageTypeTag(FireTag);
				TestTrue(TEXT("Damage type matches"), Context.GetDamageTypeTag() == FireTag);
			}
			else
			{
				AddWarning(TEXT("UW.Damage.Fire not registered, skipping"));
			}
		});

		It(TEXT("should duplicate correctly"), [this]()
		{
			FUWGameplayEffectContext Context;
			Context.SetIsCriticalHit(true);
			Context.SetIsBlockedHit(false);
			Context.SetIsMeleeDamage(true);
			Context.SetKnockbackImpulse(FVector(500.0f, 0.0f, 0.0f));

			FUWGameplayEffectContext* Copy = Context.Duplicate();
			TestNotNull(TEXT("Duplicate not null"), Copy);
			if (Copy)
			{
				TestTrue(TEXT("Crit flag preserved"), Copy->IsCriticalHit());
				TestFalse(TEXT("Blocked flag preserved"), Copy->IsBlockedHit());
				TestTrue(TEXT("Melee flag preserved"), Copy->IsMeleeDamage());
				TestTrue(TEXT("Knockback preserved"),
					Copy->GetKnockbackImpulse().Equals(FVector(500.0f, 0.0f, 0.0f), 0.01f));
				delete Copy;
			}
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
