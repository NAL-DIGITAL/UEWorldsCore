// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Combat/UWWeaponTypes.h"
#include "Combat/UWWeaponData.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWWeaponSpec, "UEWorlds.Combat.Weapon",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

END_DEFINE_SPEC(FUWWeaponSpec)

void FUWWeaponSpec::Define()
{
	Describe(TEXT("FUWWeaponStats Defaults"), [this]()
	{
		It(TEXT("should have sensible default values"), [this]()
		{
			FUWWeaponStats Stats;

			TestEqual(TEXT("Default damage is 25"), Stats.Damage, 25.0f);
			TestEqual(TEXT("Default fire rate is 10"), Stats.FireRate, 10.0f);
			TestEqual(TEXT("Default range is 10000"), Stats.Range, 10000.0f);
			TestEqual(TEXT("Default spread is 1"), Stats.Spread, 1.0f);
			TestEqual(TEXT("Default magazine size is 30"), Stats.MagazineSize, 30);
			TestEqual(TEXT("Default reload time is 2"), Stats.ReloadTime, 2.0f);
			TestEqual(TEXT("Default burst count is 3"), Stats.BurstCount, 3);
			TestEqual(TEXT("Default headshot multiplier is 2"), Stats.HeadshotMultiplier, 2.0f);
		});
	});

	Describe(TEXT("FUWWeaponState"), [this]()
	{
		It(TEXT("should initialize with zero ammo"), [this]()
		{
			FUWWeaponState State;

			TestEqual(TEXT("Default current ammo is 0"), State.CurrentAmmo, 0);
			TestEqual(TEXT("Default reserve ammo is 0"), State.ReserveAmmo, 0);
			TestFalse(TEXT("Not reloading by default"), State.bIsReloading);
			TestFalse(TEXT("Not firing by default"), State.bIsFiring);
			TestEqual(TEXT("Default last fire time is 0"), State.LastFireTime, 0.0f);
		});

		It(TEXT("should track ammo consumption"), [this]()
		{
			FUWWeaponState State;
			FUWWeaponStats Stats;
			Stats.MagazineSize = 30;

			// Initialize magazine
			State.CurrentAmmo = Stats.MagazineSize;
			State.ReserveAmmo = 90;

			// Fire 5 rounds
			for (int32 i = 0; i < 5; ++i)
			{
				if (State.CurrentAmmo > 0)
				{
					State.CurrentAmmo--;
				}
			}

			TestEqual(TEXT("25 rounds remaining in magazine"), State.CurrentAmmo, 25);
			TestEqual(TEXT("Reserve unchanged"), State.ReserveAmmo, 90);
		});

		It(TEXT("should reload from reserve"), [this]()
		{
			FUWWeaponStats Stats;
			Stats.MagazineSize = 30;

			FUWWeaponState State;
			State.CurrentAmmo = 5;
			State.ReserveAmmo = 60;

			// Simulate reload
			int32 AmmoNeeded = Stats.MagazineSize - State.CurrentAmmo; // 25
			int32 AmmoToTransfer = FMath::Min(AmmoNeeded, State.ReserveAmmo);
			State.CurrentAmmo += AmmoToTransfer;
			State.ReserveAmmo -= AmmoToTransfer;

			TestEqual(TEXT("Magazine fully loaded"), State.CurrentAmmo, 30);
			TestEqual(TEXT("Reserve reduced by 25"), State.ReserveAmmo, 35);
		});

		It(TEXT("should handle partial reload when reserve is low"), [this]()
		{
			FUWWeaponStats Stats;
			Stats.MagazineSize = 30;

			FUWWeaponState State;
			State.CurrentAmmo = 20;
			State.ReserveAmmo = 5;

			int32 AmmoNeeded = Stats.MagazineSize - State.CurrentAmmo; // 10
			int32 AmmoToTransfer = FMath::Min(AmmoNeeded, State.ReserveAmmo); // 5
			State.CurrentAmmo += AmmoToTransfer;
			State.ReserveAmmo -= AmmoToTransfer;

			TestEqual(TEXT("Magazine partially loaded to 25"), State.CurrentAmmo, 25);
			TestEqual(TEXT("Reserve depleted"), State.ReserveAmmo, 0);
		});

		It(TEXT("should not fire when magazine is empty"), [this]()
		{
			FUWWeaponState State;
			State.CurrentAmmo = 0;

			bool bCanFire = State.CurrentAmmo > 0 && !State.bIsReloading;
			TestFalse(TEXT("Cannot fire with empty magazine"), bCanFire);
		});

		It(TEXT("should not fire while reloading"), [this]()
		{
			FUWWeaponState State;
			State.CurrentAmmo = 15;
			State.bIsReloading = true;

			bool bCanFire = State.CurrentAmmo > 0 && !State.bIsReloading;
			TestFalse(TEXT("Cannot fire while reloading"), bCanFire);
		});
	});

	Describe(TEXT("HeadshotDamage"), [this]()
	{
		It(TEXT("should multiply base damage by headshot multiplier"), [this]()
		{
			FUWWeaponStats Stats;
			Stats.Damage = 25.0f;
			Stats.HeadshotMultiplier = 2.0f;

			float HeadshotDamage = Stats.Damage * Stats.HeadshotMultiplier;
			TestEqual(TEXT("25 * 2.0 = 50 headshot damage"), HeadshotDamage, 50.0f);
		});

		It(TEXT("should apply higher multipliers for snipers"), [this]()
		{
			FUWWeaponStats Stats;
			Stats.Damage = 80.0f;
			Stats.HeadshotMultiplier = 4.0f;

			float HeadshotDamage = Stats.Damage * Stats.HeadshotMultiplier;
			TestEqual(TEXT("80 * 4.0 = 320 sniper headshot"), HeadshotDamage, 320.0f);
		});
	});

	Describe(TEXT("WeaponTypes"), [this]()
	{
		It(TEXT("should have all expected weapon types"), [this]()
		{
			TestEqual(TEXT("Hitscan is 0"), (uint8)EUWWeaponType::Hitscan, (uint8)0);
			TestEqual(TEXT("Projectile is 1"), (uint8)EUWWeaponType::Projectile, (uint8)1);
			TestEqual(TEXT("Melee is 2"), (uint8)EUWWeaponType::Melee, (uint8)2);
			TestEqual(TEXT("Beam is 3"), (uint8)EUWWeaponType::Beam, (uint8)3);
		});

		It(TEXT("should have all expected fire modes"), [this]()
		{
			TestEqual(TEXT("Single is 0"), (uint8)EUWFireMode::Single, (uint8)0);
			TestEqual(TEXT("Burst is 1"), (uint8)EUWFireMode::Burst, (uint8)1);
			TestEqual(TEXT("Auto is 2"), (uint8)EUWFireMode::Auto, (uint8)2);
		});

		It(TEXT("should have all expected weapon slots"), [this]()
		{
			TestEqual(TEXT("Primary is 0"), (uint8)EUWWeaponSlot::Primary, (uint8)0);
			TestEqual(TEXT("Secondary is 1"), (uint8)EUWWeaponSlot::Secondary, (uint8)1);
			TestEqual(TEXT("Melee is 2"), (uint8)EUWWeaponSlot::Melee, (uint8)2);
			TestEqual(TEXT("Special is 3"), (uint8)EUWWeaponSlot::Special, (uint8)3);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
