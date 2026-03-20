// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Objects/UWBall.h"

#if WITH_DEV_AUTOMATION_TESTS

// ============================================================================
// Test: Contact kick defaults
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBallContactKickDefaults,
	"UEWorlds.Gameplay.Ball.ContactKickDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBallContactKickDefaults::RunTest(const FString& Parameters)
{
	auto* Ball = NewObject<AUWBall>();
	TestNotNull(TEXT("Ball created"), Ball);

	// Contact kick is opt-in (off by default for backward compat with basketball mode)
	TestFalse(TEXT("bContactKick default false"), Ball->bContactKick);
	TestEqual(TEXT("ContactForceMultiplier default"), Ball->ContactForceMultiplier, 3.0f);
	TestEqual(TEXT("MinContactSpeed default"), Ball->MinContactSpeed, 200.0f);
	TestEqual(TEXT("MaxBallSpeed default"), Ball->MaxBallSpeed, 6000.0f);
	TestTrue(TEXT("ContactLiftBias in range"), Ball->ContactLiftBias >= 0.0f && Ball->ContactLiftBias <= 1.0f);

	return true;
}

// ============================================================================
// Test: Soccer-style ball config (kick-only + contact kick)
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBallSoccerConfig,
	"UEWorlds.Gameplay.Ball.SoccerConfig",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBallSoccerConfig::RunTest(const FString& Parameters)
{
	auto* Ball = NewObject<AUWBall>();

	// Configure for soccer/Rocket League style
	Ball->bCanBeCarried = false;
	Ball->bContactKick = true;
	Ball->ContactForceMultiplier = 3.0f;
	Ball->MinContactSpeed = 200.0f;
	Ball->MaxBallSpeed = 6000.0f;

	TestFalse(TEXT("Cannot carry"), Ball->bCanBeCarried);
	TestTrue(TEXT("Contact kick enabled"), Ball->bContactKick);

	// Verify kick-only mode rejects pickup
	TestFalse(TEXT("Pickup rejected"), Ball->TryPickup(nullptr));

	return true;
}

// ============================================================================
// Test: Max ball speed is positive
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBallMaxSpeedValid,
	"UEWorlds.Gameplay.Ball.MaxBallSpeedValid",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBallMaxSpeedValid::RunTest(const FString& Parameters)
{
	auto* Ball = NewObject<AUWBall>();
	TestTrue(TEXT("MaxBallSpeed positive"), Ball->MaxBallSpeed > 0.0f);
	TestTrue(TEXT("MaxBallSpeed > MinContactSpeed"), Ball->MaxBallSpeed > Ball->MinContactSpeed);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
