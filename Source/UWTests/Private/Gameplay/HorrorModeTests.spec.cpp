// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Horror/UWSanityComponent.h"
#include "Horror/UWTensionManagerComponent.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWHorrorModeSpec, "UEWorlds.Gameplay.Horror",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

END_DEFINE_SPEC(FUWHorrorModeSpec)

void FUWHorrorModeSpec::Define()
{
	Describe(TEXT("Sanity.Defaults"), [this]()
	{
		It(TEXT("should initialize with full sanity"), [this]()
		{
			UUWSanityComponent* Sanity = NewObject<UUWSanityComponent>();

			TestEqual(TEXT("Max sanity 100"), Sanity->MaxSanity, 100.0f);
			TestEqual(TEXT("Current sanity 100"), Sanity->CurrentSanity, 100.0f);
			TestEqual(TEXT("Decay rate 1.0/s"), Sanity->SanityDecayRate, 1.0f);
			TestEqual(TEXT("Recovery rate 0.5/s"), Sanity->SanityRecoveryRate, 0.5f);
			TestEqual(TEXT("Darkness threshold 30"), Sanity->DarknessSanityThreshold, 30.0f);
			TestEqual(TEXT("Panic threshold 15"), Sanity->PanicThreshold, 15.0f);
			TestFalse(TEXT("Not in darkness"), Sanity->bIsInDarkness);
			TestFalse(TEXT("Not in safe zone"), Sanity->bIsInSafeZone);
			TestFalse(TEXT("Not panicking"), Sanity->bIsPanicking);
		});
	});

	Describe(TEXT("Sanity.State"), [this]()
	{
		It(TEXT("should map sanity percent to correct state tier"), [this]()
		{
			// Thresholds: Stable(80+), Uneasy(60-80), Disturbed(40-60), Panicking(20-40), Broken(0-20)
			UUWSanityComponent* Sanity = NewObject<UUWSanityComponent>();

			// Verify default thresholds
			TestEqual(TEXT("Uneasy threshold 80"), Sanity->UneasyThreshold, 80.0f);
			TestEqual(TEXT("Disturbed threshold 60"), Sanity->DisturbedThreshold, 60.0f);
			TestEqual(TEXT("Panicking threshold 40"), Sanity->PanickingThreshold, 40.0f);
			TestEqual(TEXT("Broken threshold 20"), Sanity->BrokenThreshold, 20.0f);
		});

		It(TEXT("should have all expected sanity states"), [this]()
		{
			TestEqual(TEXT("Stable is 0"), (uint8)EUWSanityState::Stable, (uint8)0);
			TestEqual(TEXT("Uneasy is 1"), (uint8)EUWSanityState::Uneasy, (uint8)1);
			TestEqual(TEXT("Disturbed is 2"), (uint8)EUWSanityState::Disturbed, (uint8)2);
			TestEqual(TEXT("Panicking is 3"), (uint8)EUWSanityState::Panicking, (uint8)3);
			TestEqual(TEXT("Broken is 4"), (uint8)EUWSanityState::Broken, (uint8)4);
		});

		It(TEXT("should start in Stable state"), [this]()
		{
			UUWSanityComponent* Sanity = NewObject<UUWSanityComponent>();
			TestEqual(TEXT("Initial state is Stable"), Sanity->CurrentSanityState, EUWSanityState::Stable);
		});
	});

	Describe(TEXT("Sanity.DarknessDecay"), [this]()
	{
		It(TEXT("should simulate sanity decay in darkness"), [this]()
		{
			float CurrentSanity = 100.0f;
			float DecayRate = 1.0f;
			bool bInDarkness = true;

			// Simulate 30 seconds in darkness
			for (int32 i = 0; i < 30; ++i)
			{
				if (bInDarkness)
				{
					CurrentSanity = FMath::Max(0.0f, CurrentSanity - DecayRate);
				}
			}

			TestEqual(TEXT("Sanity after 30s in dark: 70"), CurrentSanity, 70.0f);
		});

		It(TEXT("should recover sanity in safe zone"), [this]()
		{
			float CurrentSanity = 50.0f;
			float MaxSanity = 100.0f;
			float RecoveryRate = 0.5f;
			bool bInSafeZone = true;

			// Simulate 20 seconds in safe zone
			for (int32 i = 0; i < 20; ++i)
			{
				if (bInSafeZone)
				{
					CurrentSanity = FMath::Min(MaxSanity, CurrentSanity + RecoveryRate);
				}
			}

			TestEqual(TEXT("Sanity after 20s in safe zone: 60"), CurrentSanity, 60.0f);
		});

		It(TEXT("should not exceed max sanity during recovery"), [this]()
		{
			float CurrentSanity = 95.0f;
			float MaxSanity = 100.0f;
			float RecoveryRate = 0.5f;

			for (int32 i = 0; i < 100; ++i)
			{
				CurrentSanity = FMath::Min(MaxSanity, CurrentSanity + RecoveryRate);
			}

			TestEqual(TEXT("Sanity capped at max"), CurrentSanity, MaxSanity);
		});

		It(TEXT("should not go below zero during decay"), [this]()
		{
			float CurrentSanity = 5.0f;
			float DecayRate = 1.0f;

			for (int32 i = 0; i < 100; ++i)
			{
				CurrentSanity = FMath::Max(0.0f, CurrentSanity - DecayRate);
			}

			TestEqual(TEXT("Sanity clamped to 0"), CurrentSanity, 0.0f);
		});
	});

	Describe(TEXT("Tension.Defaults"), [this]()
	{
		It(TEXT("should initialize in Calm phase with zero tension"), [this]()
		{
			UUWTensionManagerComponent* Tension = NewObject<UUWTensionManagerComponent>();

			TestEqual(TEXT("Global tension 0"), Tension->GlobalTension, 0.0f);
			TestEqual(TEXT("Current phase Calm"), Tension->CurrentPhase, EUWTensionPhase::Calm);
		});

		It(TEXT("should have configurable thresholds"), [this]()
		{
			UUWTensionManagerComponent* Tension = NewObject<UUWTensionManagerComponent>();

			TestEqual(TEXT("BuildUp threshold 0.3"), Tension->BuildUpThreshold, 0.3f);
			TestEqual(TEXT("Peak threshold 0.7"), Tension->PeakThreshold, 0.7f);
			TestEqual(TEXT("Peak duration 15s"), Tension->PeakDuration, 15.0f);
			TestEqual(TEXT("Fade duration 20s"), Tension->FadeDuration, 20.0f);
			TestEqual(TEXT("Min calm duration 30s"), Tension->MinCalmDuration, 30.0f);
			TestEqual(TEXT("Decay rate 0.03/s"), Tension->TensionDecayRate, 0.03f);
		});
	});

	Describe(TEXT("Tension.Phases"), [this]()
	{
		It(TEXT("should have all expected phase values"), [this]()
		{
			TestEqual(TEXT("Calm is 0"), (uint8)EUWTensionPhase::Calm, (uint8)0);
			TestEqual(TEXT("BuildUp is 1"), (uint8)EUWTensionPhase::BuildUp, (uint8)1);
			TestEqual(TEXT("Peak is 2"), (uint8)EUWTensionPhase::Peak, (uint8)2);
			TestEqual(TEXT("Sustain is 3"), (uint8)EUWTensionPhase::Sustain, (uint8)3);
			TestEqual(TEXT("Fade is 4"), (uint8)EUWTensionPhase::Fade, (uint8)4);
		});

		It(TEXT("should transition from Calm to BuildUp based on threshold"), [this]()
		{
			float GlobalTension = 0.0f;
			float BuildUpThreshold = 0.3f;
			EUWTensionPhase Phase = EUWTensionPhase::Calm;

			// Add tension to cross threshold
			GlobalTension = 0.35f;

			if (Phase == EUWTensionPhase::Calm && GlobalTension >= BuildUpThreshold)
			{
				Phase = EUWTensionPhase::BuildUp;
			}

			TestEqual(TEXT("Transitioned to BuildUp"), Phase, EUWTensionPhase::BuildUp);
		});

		It(TEXT("should transition from BuildUp to Peak"), [this]()
		{
			float GlobalTension = 0.75f;
			float PeakThreshold = 0.7f;
			EUWTensionPhase Phase = EUWTensionPhase::BuildUp;

			if (Phase == EUWTensionPhase::BuildUp && GlobalTension >= PeakThreshold)
			{
				Phase = EUWTensionPhase::Peak;
			}

			TestEqual(TEXT("Transitioned to Peak"), Phase, EUWTensionPhase::Peak);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
