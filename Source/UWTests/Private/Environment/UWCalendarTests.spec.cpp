// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWCalendarSubsystem: dates, months, years, named days and seasons on top of the
// AUWDayNightCycle's 0-1 time. Previously untested.
//
// The subsystem is a UTickableWorldSubsystem, so Initialize() has already run by the time the
// world exists - a test that wants a different calendar shape has to set the configuration and
// then re-run the parts of Initialize it cares about (SetDate recomputes the season, which is
// all that Initialize does beyond naming).

#include "Misc/AutomationTest.h"
#include "Environment/UWCalendarSubsystem.h"
#include "Environment/UWDayNightCycle.h"
#include "Environment/UWEnvironmentTestDoubles.h"
#include "GameFramework/Actor.h"
#include "EngineUtils.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWCalendarSpec, "UW.Environment.Calendar",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	UWorld* TestWorld = nullptr;

	UUWCalendarSubsystem* Calendar() const
	{
		return TestWorld ? TestWorld->GetSubsystem<UUWCalendarSubsystem>() : nullptr;
	}

	void TestSeasonEquals(const FString& What, EUWSeason Actual, EUWSeason Expected)
	{
		if (Actual != Expected)
		{
			AddError(FString::Printf(TEXT("%s: expected %s, got %s"), *What,
				*UEnum::GetValueAsString(Expected), *UEnum::GetValueAsString(Actual)));
		}
	}

	static void TickActor(AActor* Actor, float DeltaTime)
	{
		if (Actor)
		{
			Actor->Tick(DeltaTime);
		}
	}

	AUWDayNightCycle* SpawnCycle(float StartTime)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AUWDayNightCycle* Cycle = TestWorld->SpawnActor<AUWDayNightCycle>(
			AUWDayNightCycle::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (Cycle)
		{
			Cycle->StartTimeOfDay = StartTime;
			Cycle->DispatchBeginPlay();
		}
		return Cycle;
	}

END_DEFINE_SPEC(FUWCalendarSpec)

void FUWCalendarSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("CalendarTestWorld")));
		TestNotNull(TEXT("TestWorld created"), TestWorld);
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

	It(TEXT("starts on day one of year one with generated names"), [this]()
	{
		UUWCalendarSubsystem* C = Calendar();
		if (!TestNotNull(TEXT("calendar subsystem exists"), C)) { return; }

		TestEqual(TEXT("year"), C->CurrentDate.Year, 1);
		TestEqual(TEXT("month"), C->CurrentDate.Month, 1);
		TestEqual(TEXT("day"), C->CurrentDate.Day, 1);
		TestEqual(TEXT("no days elapsed"), C->TotalDaysElapsed, 0);
		TestSeasonEquals(TEXT("the year opens in spring"), C->GetSeason(), EUWSeason::Spring);

		// Initialize fills both name arrays so no caller ever sees an empty label.
		TestEqual(TEXT("a name per day of the week"), C->DayNames.Num(), C->DaysPerWeek);
		TestEqual(TEXT("a name per month"), C->MonthNames.Num(), C->MonthsPerYear);
		TestEqual(TEXT("first day"), C->GetDayName().ToString(), FString(TEXT("Day 1")));
		TestEqual(TEXT("first month"), C->GetMonthName().ToString(), FString(TEXT("Month 1")));
		TestEqual(TEXT("formatted"), C->GetFormattedDate(),
			FString(TEXT("Day 1, 1 Month 1, Year 1")));
	});

	It(TEXT("names an out-of-range month or day without crashing"), [this]()
	{
		UUWCalendarSubsystem* C = Calendar();
		if (!C) { return; }

		TestEqual(TEXT("month 99"), C->GetMonthNameByIndex(99).ToString(), FString(TEXT("Month 99")));
		TestEqual(TEXT("day index 99"), C->GetDayNameByIndex(99).ToString(), FString(TEXT("Day 100")));
		TestEqual(TEXT("negative day index"), C->GetDayNameByIndex(-1).ToString(), FString(TEXT("Day 0")));
	});

	It(TEXT("advances a day, cycling the day of the week"), [this]()
	{
		UUWCalendarSubsystem* C = Calendar();
		if (!C) { return; }

		C->AdvanceDays(1);
		TestEqual(TEXT("second day"), C->CurrentDate.Day, 2);
		TestEqual(TEXT("second day of the week"), C->CurrentDate.DayOfWeek, 1);
		TestEqual(TEXT("one day elapsed"), C->TotalDaysElapsed, 1);

		// A seven-day week comes back round to index 0 on the eighth day.
		C->AdvanceDays(6);
		TestEqual(TEXT("eighth day of the month"), C->CurrentDate.Day, 8);
		TestEqual(TEXT("back to the first day of the week"), C->CurrentDate.DayOfWeek, 0);
	});

	It(TEXT("rolls over the month and the year"), [this]()
	{
		UUWCalendarSubsystem* C = Calendar();
		if (!C) { return; }

		UUWCalendarListener* L = NewObject<UUWCalendarListener>(TestWorld);
		C->OnDateChanged.AddDynamic(L, &UUWCalendarListener::OnDateChanged);
		C->OnNewMonth.AddDynamic(L, &UUWCalendarListener::OnNewMonth);
		C->OnNewYear.AddDynamic(L, &UUWCalendarListener::OnNewYear);

		// 30 days a month by default: day 30 -> day 1 of month 2.
		C->AdvanceDays(30);
		TestEqual(TEXT("first of the second month"), C->CurrentDate.Day, 1);
		TestEqual(TEXT("second month"), C->CurrentDate.Month, 2);
		TestEqual(TEXT("one month boundary crossed"), L->NewMonth, 1);
		TestEqual(TEXT("no year boundary yet"), L->NewYear, 0);
		TestEqual(TEXT("a date change per day"), L->DateChanged, 30);

		// 12 months of 30 days = 360; 330 more days reaches the first of year two.
		C->AdvanceDays(330);
		TestEqual(TEXT("year two"), C->CurrentDate.Year, 2);
		TestEqual(TEXT("first month"), C->CurrentDate.Month, 1);
		TestEqual(TEXT("first day"), C->CurrentDate.Day, 1);
		TestEqual(TEXT("twelve month boundaries in a year"), L->NewMonth, 12);
		TestEqual(TEXT("one year boundary"), L->NewYear, 1);
		TestEqual(TEXT("the new year is reported as two"), L->LastYearValue, 2);
		TestEqual(TEXT("360 days elapsed"), C->TotalDaysElapsed, 360);
	});

	It(TEXT("divides a twelve-month year into four equal seasons"), [this]()
	{
		UUWCalendarSubsystem* C = Calendar();
		if (!C) { return; }

		const EUWSeason Expected[12] = {
			EUWSeason::Spring, EUWSeason::Spring, EUWSeason::Spring,
			EUWSeason::Summer, EUWSeason::Summer, EUWSeason::Summer,
			EUWSeason::Autumn, EUWSeason::Autumn, EUWSeason::Autumn,
			EUWSeason::Winter, EUWSeason::Winter, EUWSeason::Winter
		};

		for (int32 Month = 1; Month <= 12; ++Month)
		{
			FUWCalendarDate D;
			D.Year = 1;
			D.Month = Month;
			D.Day = 1;
			C->SetDate(D);
			TestSeasonEquals(FString::Printf(TEXT("month %d"), Month),
				C->GetSeason(), Expected[Month - 1]);
		}
	});

	It(TEXT("honours an explicit month-to-season map"), [this]()
	{
		UUWCalendarSubsystem* C = Calendar();
		if (!C) { return; }

		// A world where it is winter all year except for one month of summer.
		C->MonthToSeason.Init(EUWSeason::Winter, C->MonthsPerYear);
		C->MonthToSeason[6] = EUWSeason::Summer; // month 7

		UUWCalendarListener* L = NewObject<UUWCalendarListener>(TestWorld);
		C->OnSeasonChanged.AddDynamic(L, &UUWCalendarListener::OnSeasonChanged);

		FUWCalendarDate D;
		D.Year = 1;
		D.Month = 7;
		D.Day = 1;
		C->SetDate(D);
		TestSeasonEquals(TEXT("month seven is the summer"), C->GetSeason(), EUWSeason::Summer);
		TestEqual(TEXT("season name"), C->GetSeasonName().ToString(), FString(TEXT("Summer")));
		TestEqual(TEXT("one season change"), L->SeasonChanged, 1);
		TestSeasonEquals(TEXT("it was spring before"), L->LastOldSeason, EUWSeason::Spring);

		D.Month = 8;
		C->SetDate(D);
		TestSeasonEquals(TEXT("and month eight is winter again"), C->GetSeason(), EUWSeason::Winter);
		TestEqual(TEXT("two season changes"), L->SeasonChanged, 2);
	});

	It(TEXT("cycles the seasons directly in a year of fewer than four months"), [this]()
	{
		UUWCalendarSubsystem* C = Calendar();
		if (!C) { return; }

		C->MonthsPerYear = 3;
		const EUWSeason Expected[3] = { EUWSeason::Spring, EUWSeason::Summer, EUWSeason::Autumn };

		for (int32 Month = 1; Month <= 3; ++Month)
		{
			FUWCalendarDate D;
			D.Year = 1;
			D.Month = Month;
			D.Day = 1;
			C->SetDate(D);
			TestSeasonEquals(FString::Printf(TEXT("month %d of three"), Month),
				C->GetSeason(), Expected[Month - 1]);
		}
	});

	It(TEXT("clamps a date that does not exist"), [this]()
	{
		UUWCalendarSubsystem* C = Calendar();
		if (!C) { return; }

		FUWCalendarDate D;
		D.Year = -40;
		D.Month = 99;
		D.Day = 500;
		D.DayOfWeek = 99;
		C->SetDate(D);

		TestEqual(TEXT("year one is the earliest"), C->CurrentDate.Year, 1);
		TestEqual(TEXT("month clamped to the last of the year"), C->CurrentDate.Month, C->MonthsPerYear);
		TestEqual(TEXT("day clamped to the last of the month"), C->CurrentDate.Day, C->DaysPerMonth);
		TestEqual(TEXT("day of week clamped inside the week"), C->CurrentDate.DayOfWeek, C->DaysPerWeek - 1);
	});

	It(TEXT("reports a date change only when the date really changes"), [this]()
	{
		UUWCalendarSubsystem* C = Calendar();
		if (!C) { return; }

		UUWCalendarListener* L = NewObject<UUWCalendarListener>(TestWorld);
		C->OnDateChanged.AddDynamic(L, &UUWCalendarListener::OnDateChanged);

		FUWCalendarDate D = C->GetCurrentDate();
		C->SetDate(D);
		TestEqual(TEXT("the same date is not a change"), L->DateChanged, 0);

		D.Day = 5;
		C->SetDate(D);
		TestEqual(TEXT("a different day is"), L->DateChanged, 1);
		TestEqual(TEXT("and the old date came with it"), L->LastOldDate.Day, 1);
		TestEqual(TEXT("as did the new one"), L->LastNewDate.Day, 5);
	});

	It(TEXT("reads the clock from the day/night cycle and advances the date at midnight"), [this]()
	{
		UUWCalendarSubsystem* C = Calendar();
		AUWDayNightCycle* Cycle = SpawnCycle(0.5f); // noon
		if (!C || !Cycle) { return; }

		UUWCalendarListener* L = NewObject<UUWCalendarListener>(TestWorld);
		C->OnDateChanged.AddDynamic(L, &UUWCalendarListener::OnDateChanged);

		// First tick finds the actor and reads the clock off it.
		C->Tick(0.016f);
		TestTrue(TEXT("found the cycle"), C->GetDayNightCycle() == Cycle);
		TestEqual(TEXT("noon is twelve o'clock"), C->GetCurrentTime().Hour, 12);
		TestEqual(TEXT("on the hour"), C->GetCurrentTime().Minute, 0);
		TestEqual(TEXT("no day has passed"), L->DateChanged, 0);

		// 18:30.
		Cycle->SetTimeOfDay(0.771f);
		C->Tick(0.016f);
		TestEqual(TEXT("hour"), C->GetCurrentTime().Hour, 18);
		TestEqual(TEXT("minute"), C->GetCurrentTime().Minute, 30);
		TestEqual(TEXT("still the same day"), L->DateChanged, 0);
		TestEqual(TEXT("formatted date and time"), C->GetFormattedDateTime(),
			FString(TEXT("Day 1, 1 Month 1, Year 1 - 18:30")));

		// Past midnight: the time of day drops by nearly a whole day, which is the only
		// signal the calendar gets that a day has ended.
		Cycle->SetTimeOfDay(0.01f);
		C->Tick(0.016f);
		TestEqual(TEXT("one day passed"), L->DateChanged, 1);
		TestEqual(TEXT("it is the second"), C->CurrentDate.Day, 2);

		// A small step backwards is jitter, not a new day.
		Cycle->SetTimeOfDay(0.005f);
		C->Tick(0.016f);
		TestEqual(TEXT("still one day passed"), L->DateChanged, 1);
	});

	It(TEXT("Perf: does not sweep the world every tick when there is no cycle to find"), [this]()
	{
		UUWCalendarSubsystem* C = Calendar();
		if (!C) { return; }

		// Most levels have no AUWDayNightCycle at all. The search must not turn into a full
		// TActorIterator over the level on every single frame for the whole session.
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		for (int32 i = 0; i < 2000; ++i)
		{
			TestWorld->SpawnActor<AActor>(AActor::StaticClass(),
				FVector(static_cast<float>(i), 0.0f, 0.0f), FRotator::ZeroRotator, Params);
		}

		// The fixture has to be real, or the measurement below means nothing: a perf test
		// over an empty world would pass however slow the sweep is.
		int32 ActorsInWorld = 0;
		for (TActorIterator<AActor> It(TestWorld); It; ++It)
		{
			++ActorsInWorld;
		}
		TestTrue(FString::Printf(TEXT("the world really holds the actors (%d)"), ActorsInWorld),
			ActorsInWorld >= 2000);

		const int32 Iterations = 300;
		const double Start = FPlatformTime::Seconds();
		for (int32 i = 0; i < Iterations; ++i)
		{
			C->Tick(0.016f);
		}
		const double MsPerTick = (FPlatformTime::Seconds() - Start) * 1000.0 / Iterations;

		UE_LOG(LogTemp, Display, TEXT("LogUWCalendarPerf: Tick with no cycle, 2000 actors: %.4f ms/tick"),
			MsPerTick);
		TestTrue(FString::Printf(TEXT("a tick costs under 0.05 ms (was %.4f)"), MsPerTick),
			MsPerTick < 0.05);

		// And it must still find a cycle that appears later.
		AUWDayNightCycle* Cycle = SpawnCycle(0.5f);
		for (int32 i = 0; i < 200; ++i)
		{
			C->Tick(0.016f);
		}
		TestTrue(TEXT("a cycle spawned later is still picked up"), C->GetDayNightCycle() == Cycle);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
