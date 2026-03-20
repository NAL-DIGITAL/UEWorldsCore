// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Objects/UWBoostPickup.h"

#if WITH_DEV_AUTOMATION_TESTS

// ============================================================================
// Test: BoostPickup class exists and inherits UWPrimitive
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoostPickupClassExists,
	"UEWorlds.Gameplay.BoostPickup.ClassExists",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBoostPickupClassExists::RunTest(const FString& Parameters)
{
	UClass* PickupClass = AUWBoostPickup::StaticClass();
	TestNotNull(TEXT("BoostPickup class exists"), PickupClass);
	TestTrue(TEXT("Inherits AUWPrimitive"), PickupClass->IsChildOf(AUWPrimitive::StaticClass()));

	return true;
}

// ============================================================================
// Test: Small pickup defaults
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoostPickupSmallDefaults,
	"UEWorlds.Gameplay.BoostPickup.SmallDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBoostPickupSmallDefaults::RunTest(const FString& Parameters)
{
	auto* Pickup = NewObject<AUWBoostPickup>();

	TestEqual(TEXT("BoostAmount default"), Pickup->BoostAmount, 12.0f);
	TestFalse(TEXT("Not full boost by default"), Pickup->bFullBoost);
	TestEqual(TEXT("RespawnTime default"), Pickup->RespawnTime, 4.0f);
	TestTrue(TEXT("Available by default"), Pickup->bIsAvailable);
	TestTrue(TEXT("RequireNotFull default"), Pickup->bRequireNotFull);

	return true;
}

// ============================================================================
// Test: Large pickup config (full boost, longer respawn)
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoostPickupLargeConfig,
	"UEWorlds.Gameplay.BoostPickup.LargeConfig",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBoostPickupLargeConfig::RunTest(const FString& Parameters)
{
	auto* Pickup = NewObject<AUWBoostPickup>();

	// Configure as large pickup (Rocket League corner pads)
	Pickup->bFullBoost = true;
	Pickup->RespawnTime = 10.0f;

	TestTrue(TEXT("Full boost enabled"), Pickup->bFullBoost);
	TestEqual(TEXT("10s respawn"), Pickup->RespawnTime, 10.0f);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
