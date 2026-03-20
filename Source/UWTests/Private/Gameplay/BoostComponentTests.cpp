// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Components/UWBoostComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

// ============================================================================
// Test: Boost component defaults
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoostComponentDefaults,
	"UEWorlds.Gameplay.Boost.ComponentDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBoostComponentDefaults::RunTest(const FString& Parameters)
{
	auto* Boost = NewObject<UUWBoostComponent>();
	TestNotNull(TEXT("Component created"), Boost);

	TestEqual(TEXT("MaxBoost"), Boost->MaxBoost, 100.0f);
	TestEqual(TEXT("StartingBoost"), Boost->StartingBoost, 33.0f);
	TestTrue(TEXT("BoostConsumptionRate positive"), Boost->BoostConsumptionRate > 0.0f);
	TestTrue(TEXT("BoostAcceleration positive"), Boost->BoostAcceleration > 0.0f);
	TestTrue(TEXT("BoostMaxSpeed positive"), Boost->BoostMaxSpeed > 0.0f);
	TestFalse(TEXT("Not boosting initially"), Boost->IsBoosting());

	return true;
}

// ============================================================================
// Test: AddBoost clamps to max
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoostAddClampsToMax,
	"UEWorlds.Gameplay.Boost.AddClampsToMax",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBoostAddClampsToMax::RunTest(const FString& Parameters)
{
	auto* Boost = NewObject<UUWBoostComponent>();
	Boost->MaxBoost = 100.0f;
	Boost->CurrentBoost = 50.0f;

	Boost->AddBoost(200.0f);
	TestEqual(TEXT("Clamped to max"), Boost->CurrentBoost, 100.0f);
	TestTrue(TEXT("100% boost"), FMath::IsNearlyEqual(Boost->GetBoostPercent(), 1.0f));

	return true;
}

// ============================================================================
// Test: FillBoost sets to max
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoostFill,
	"UEWorlds.Gameplay.Boost.FillSetsToMax",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBoostFill::RunTest(const FString& Parameters)
{
	auto* Boost = NewObject<UUWBoostComponent>();
	Boost->MaxBoost = 100.0f;
	Boost->CurrentBoost = 10.0f;

	Boost->FillBoost();
	TestEqual(TEXT("Filled to max"), Boost->CurrentBoost, 100.0f);

	return true;
}

// ============================================================================
// Test: GetBoostPercent returns correct ratio
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoostPercent,
	"UEWorlds.Gameplay.Boost.PercentCalculation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBoostPercent::RunTest(const FString& Parameters)
{
	auto* Boost = NewObject<UUWBoostComponent>();
	Boost->MaxBoost = 100.0f;

	Boost->CurrentBoost = 0.0f;
	TestTrue(TEXT("0% at zero"), FMath::IsNearlyEqual(Boost->GetBoostPercent(), 0.0f));

	Boost->CurrentBoost = 50.0f;
	TestTrue(TEXT("50% at half"), FMath::IsNearlyEqual(Boost->GetBoostPercent(), 0.5f));

	Boost->CurrentBoost = 100.0f;
	TestTrue(TEXT("100% at max"), FMath::IsNearlyEqual(Boost->GetBoostPercent(), 1.0f));

	return true;
}

// ============================================================================
// Test: StartBoost with no fuel does nothing
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoostStartEmpty,
	"UEWorlds.Gameplay.Boost.StartWithNoFuelFails",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBoostStartEmpty::RunTest(const FString& Parameters)
{
	auto* Boost = NewObject<UUWBoostComponent>();
	Boost->CurrentBoost = 0.0f;

	Boost->StartBoost();
	TestFalse(TEXT("Cannot boost without fuel"), Boost->IsBoosting());

	return true;
}

// ============================================================================
// Test: HasBoost query
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoostHasBoost,
	"UEWorlds.Gameplay.Boost.HasBoostQuery",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBoostHasBoost::RunTest(const FString& Parameters)
{
	auto* Boost = NewObject<UUWBoostComponent>();

	Boost->CurrentBoost = 50.0f;
	TestTrue(TEXT("Has boost at 50"), Boost->HasBoost());

	Boost->CurrentBoost = 0.0f;
	TestFalse(TEXT("No boost at 0"), Boost->HasBoost());

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
