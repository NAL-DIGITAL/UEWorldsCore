// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "History/UWHistorySubsystem.h"
#include "History/UWHistoryTypes.h"
#include "GameplayTagsManager.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWHistorySpec, "UEWorlds.Simulation.History",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FUWHistorySpec)

void FUWHistorySpec::Define()
{
	Describe(TEXT("FUWHistoricalEvent defaults"), [this]()
	{
		It(TEXT("should default to year 0, month 0, severity 0"), [this]()
		{
			FUWHistoricalEvent Evt;
			TestEqual(TEXT("Year defaults to 0"), Evt.Year, 0);
			TestEqual(TEXT("Month defaults to 0"), Evt.Month, 0);
			TestEqual(TEXT("Severity defaults to 0"), Evt.Severity, 0);
			TestTrue(TEXT("Name defaults empty"), Evt.Name.IsEmpty());
		});
	});

	Describe(TEXT("UUWHistorySubsystem generation"), [this]()
	{
		It(TEXT("GenerateHistory(50, 42) should produce some events deterministically"), [this]()
		{
			UUWHistorySubsystem* Sub = NewObject<UUWHistorySubsystem>();
			TestNotNull(TEXT("Subsystem created"), Sub);
			if (!Sub) { return; }

			const int32 CountA = Sub->GenerateHistory(50, 42);
			TestTrue(TEXT("Generated at least one event over 50 years"), CountA > 0);
			TestEqual(TEXT("LastSeed matches"), Sub->GetLastSeed(), 42);
			TestEqual(TEXT("LastYears matches"), Sub->GetLastYears(), 50);

			// Determinism: same seed → same event count.
			const int32 CountB = Sub->GenerateHistory(50, 42);
			TestEqual(TEXT("Repeat run with same seed yields same count"), CountB, CountA);

			// All events should fall within the simulated year window.
			const TArray<FUWHistoricalEvent>& AllEvents = Sub->GetAllEvents();
			bool bAllInRange = true;
			for (const FUWHistoricalEvent& Evt : AllEvents)
			{
				if (Evt.Year < 0 || Evt.Year >= 50 || Evt.Month < 0 || Evt.Month > 11)
				{
					bAllInRange = false;
					break;
				}
			}
			TestTrue(TEXT("All event Year/Month within range"), bAllInRange);
		});

		It(TEXT("Different seeds should diverge"), [this]()
		{
			UUWHistorySubsystem* A = NewObject<UUWHistorySubsystem>();
			UUWHistorySubsystem* B = NewObject<UUWHistorySubsystem>();
			if (!A || !B) { return; }

			A->GenerateHistory(50, 42);
			B->GenerateHistory(50, 1337);

			// Strict equality of event names should differ across seeds.
			const TArray<FUWHistoricalEvent>& EA = A->GetAllEvents();
			const TArray<FUWHistoricalEvent>& EB = B->GetAllEvents();
			bool bDifferent = (EA.Num() != EB.Num());
			if (!bDifferent)
			{
				for (int32 i = 0; i < EA.Num(); ++i)
				{
					if (EA[i].Name != EB[i].Name || EA[i].Year != EB[i].Year)
					{
						bDifferent = true;
						break;
					}
				}
			}
			TestTrue(TEXT("Different seeds produce different histories"), bDifferent);
		});
	});

	Describe(TEXT("UUWHistorySubsystem queries"), [this]()
	{
		It(TEXT("GetFactionEvents should be a subset of GetAllEvents"), [this]()
		{
			UUWHistorySubsystem* Sub = NewObject<UUWHistorySubsystem>();
			if (!Sub) { return; }
			Sub->GenerateHistory(50, 42);

			const FGameplayTag Civ = UGameplayTagsManager::Get().RequestGameplayTag(
				FName(TEXT("UW.Faction.Civilian")), /*ErrorIfNotFound=*/false);
			if (!Civ.IsValid())
			{
				// Tag not registered in this run — skip.
				return;
			}

			TArray<FUWHistoricalEvent> Filtered;
			Sub->GetFactionEvents(Civ, Filtered);
			TestTrue(TEXT("Filtered count <= total"), Filtered.Num() <= Sub->GetAllEvents().Num());

			for (const FUWHistoricalEvent& Evt : Filtered)
			{
				const bool bHits = (Evt.PrimaryFaction == Civ) || (Evt.SecondaryFaction == Civ);
				TestTrue(TEXT("Each filtered event references the queried faction"), bHits);
			}
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
