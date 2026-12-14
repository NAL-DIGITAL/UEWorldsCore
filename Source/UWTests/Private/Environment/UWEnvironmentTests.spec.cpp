// Copyright NALWorlds Team. All Rights Reserved.
//
// UWEnvironment had ZERO tests - weather, day/night, biome and hazard logic that nothing had
// ever executed outside a running game. These specs cover the two systems every level uses:
// UUWWeatherSubsystem and AUWDayNightCycle.
//
// Sun output is asserted through SunLight->Intensity rather than the private GetSunFactor(),
// which is the better test anyway: the light is what a player sees, and the intensity is
// exactly Lerp(0, 10, SunFactor).
//
// AUWDayNightCycle::Tick is protected, so it is called through an AActor* (AActor::Tick is
// public and virtual, so the override still runs).

#include "Misc/AutomationTest.h"
#include "Environment/UWWeatherSubsystem.h"
#include "Environment/UWDayNightCycle.h"
#include "Environment/UWEnvironmentTestDoubles.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWEnvironmentSpec, "UW.Environment",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	UWorld* TestWorld = nullptr;

	UUWWeatherSubsystem* Weather() const
	{
		return TestWorld ? TestWorld->GetSubsystem<UUWWeatherSubsystem>() : nullptr;
	}

	/** There is no TestEqual for enum class, and a raw int32 in the log is unreadable. */
	void TestWeatherEquals(const FString& What, EUWWeatherType Actual, EUWWeatherType Expected)
	{
		if (Actual != Expected)
		{
			AddError(FString::Printf(TEXT("%s: expected %s, got %s"), *What,
				*UEnum::GetValueAsString(Expected), *UEnum::GetValueAsString(Actual)));
		}
	}

	/** A cycle actor with BeginPlay routed, which is where StartTimeOfDay is applied. */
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

	static void TickActor(AActor* Actor, float DeltaTime)
	{
		if (Actor)
		{
			Actor->Tick(DeltaTime);
		}
	}

	/** SunFactor as the renderer sees it: intensity is Lerp(0, 10, SunFactor). */
	static float SunFactorOf(const AUWDayNightCycle* Cycle)
	{
		return (Cycle && Cycle->SunLight) ? (Cycle->SunLight->Intensity / 10.0f) : -1.0f;
	}

END_DEFINE_SPEC(FUWEnvironmentSpec)

void FUWEnvironmentSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("EnvironmentTestWorld")));
		TestNotNull(TEXT("TestWorld created"), TestWorld);
		// Needed for BeginPlay and for anything routed through a UFunction.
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

	// ====================================================================== weather
	Describe(TEXT("Weather"), [this]()
	{
		It(TEXT("starts clear and dry"), [this]()
		{
			UUWWeatherSubsystem* W = Weather();
			if (!TestNotNull(TEXT("weather subsystem exists"), W))
			{
				return;
			}
			TestWeatherEquals(TEXT("clear"), W->GetCurrentWeather(), EUWWeatherType::Clear);
			TestEqual(TEXT("no intensity"), W->GetWeatherIntensity(), 0.0f);
			TestFalse(TEXT("not raining"), W->IsRaining());
			TestFalse(TEXT("not snowing"), W->IsSnowing());
			TestFalse(TEXT("not stormy"), W->IsStormy());
		});

		It(TEXT("applies intensity immediately when the transition time is zero"), [this]()
		{
			UUWWeatherSubsystem* W = Weather();
			if (!W) { return; }

			W->SetWeather(EUWWeatherType::Rain, 0.8f, 0.0f);
			TestWeatherEquals(TEXT("rain"), W->GetCurrentWeather(), EUWWeatherType::Rain);
			TestEqual(TEXT("intensity is there at once"), W->GetWeatherIntensity(), 0.8f);
			TestTrue(TEXT("raining"), W->IsRaining());
		});

		It(TEXT("clamps intensity into 0..1"), [this]()
		{
			UUWWeatherSubsystem* W = Weather();
			if (!W) { return; }

			W->SetWeather(EUWWeatherType::Fog, 5.0f, 0.0f);
			TestEqual(TEXT("clamped up"), W->GetWeatherIntensity(), 1.0f);

			W->SetWeather(EUWWeatherType::Fog, -3.0f, 0.0f);
			TestEqual(TEXT("clamped down"), W->GetWeatherIntensity(), 0.0f);
		});

		It(TEXT("ramps intensity over the transition and lands exactly on target"), [this]()
		{
			UUWWeatherSubsystem* W = Weather();
			if (!W) { return; }

			W->SetWeather(EUWWeatherType::Snow, 1.0f, 4.0f);
			TestWeatherEquals(TEXT("type switches at once"), W->GetCurrentWeather(), EUWWeatherType::Snow);
			TestEqual(TEXT("intensity has not moved yet"), W->GetWeatherIntensity(), 0.0f);

			W->Tick(2.0f);
			const float Mid = W->GetWeatherIntensity();
			TestTrue(FString::Printf(TEXT("halfway through it is between (was %.3f)"), Mid),
				Mid > 0.0f && Mid < 1.0f);

			W->Tick(2.0f);
			// Exactly, not approximately: the final tick assigns the target rather than lerping.
			TestEqual(TEXT("lands on the target"), W->GetWeatherIntensity(), 1.0f);

			// And a tick past the end changes nothing.
			W->Tick(5.0f);
			TestEqual(TEXT("stays there"), W->GetWeatherIntensity(), 1.0f);
		});

		It(TEXT("announces a change of type once, with both values"), [this]()
		{
			UUWWeatherSubsystem* W = Weather();
			if (!W) { return; }

			UUWWeatherChangeListener* L = NewObject<UUWWeatherChangeListener>(TestWorld);
			W->OnWeatherChanged.AddDynamic(L, &UUWWeatherChangeListener::OnWeatherChanged);

			W->SetWeather(EUWWeatherType::Storm, 1.0f, 0.0f);
			TestEqual(TEXT("one broadcast"), L->CallCount, 1);
			TestWeatherEquals(TEXT("from clear"), L->LastOld, EUWWeatherType::Clear);
			TestWeatherEquals(TEXT("to storm"), L->LastNew, EUWWeatherType::Storm);

			// The same type again is not a change, however the intensity moves.
			W->SetWeather(EUWWeatherType::Storm, 0.3f, 0.0f);
			TestEqual(TEXT("still one broadcast"), L->CallCount, 1);
		});

		It(TEXT("classifies rain, snow and storms"), [this]()
		{
			UUWWeatherSubsystem* W = Weather();
			if (!W) { return; }

			W->SetWeather(EUWWeatherType::HeavyRain, 1.0f, 0.0f);
			TestTrue(TEXT("heavy rain is rain"), W->IsRaining());
			TestFalse(TEXT("heavy rain is not a storm"), W->IsStormy());

			W->SetWeather(EUWWeatherType::Snow, 1.0f, 0.0f);
			TestTrue(TEXT("snow is snow"), W->IsSnowing());
			TestFalse(TEXT("snow is not rain"), W->IsRaining());

			W->SetWeather(EUWWeatherType::Sandstorm, 1.0f, 0.0f);
			TestTrue(TEXT("a sandstorm is stormy"), W->IsStormy());
			TestFalse(TEXT("but not rain"), W->IsRaining());
		});

		It(TEXT("normalises wind and refuses a negative speed"), [this]()
		{
			UUWWeatherSubsystem* W = Weather();
			if (!W) { return; }

			W->SetWind(200.0f, FVector(0.0f, 3.0f, 0.0f));
			TestEqual(TEXT("speed kept"), W->WindSpeed, 200.0f);
			TestTrue(TEXT("direction normalised"), W->WindDirection.Equals(FVector(0, 1, 0), 0.001f));
			TestTrue(TEXT("velocity is speed x direction"),
				W->GetWindVelocity().Equals(FVector(0.0f, 200.0f, 0.0f), 0.01f));

			W->SetWind(-50.0f, FVector(1.0f, 0.0f, 0.0f));
			TestEqual(TEXT("negative speed becomes still air"), W->WindSpeed, 0.0f);

			// A zero direction cannot be normalised; it must not leave the world with a wind
			// that blows nowhere, because GetWindVelocity would then always be zero.
			W->SetWind(100.0f, FVector::ZeroVector);
			TestTrue(TEXT("falls back to +X"), W->WindDirection.Equals(FVector(1, 0, 0), 0.001f));
		});

		It(TEXT("raises its own wind for storms and stills it when clear"), [this]()
		{
			UUWWeatherSubsystem* W = Weather();
			if (!W) { return; }

			TestEqual(TEXT("still to begin with"), W->WindSpeed, 0.0f);

			W->SetWeather(EUWWeatherType::Storm, 1.0f, 0.0f);
			TestEqual(TEXT("a storm brings its own gale"), W->WindSpeed, 800.0f);

			// Documented quirk, pinned deliberately: the automatic wind only fires when the
			// current wind is BELOW the type's threshold, so an already-windy world keeps its
			// wind rather than having it overwritten.
			W->SetWind(900.0f, FVector(1, 0, 0));
			W->SetWeather(EUWWeatherType::HeavyRain, 1.0f, 0.0f);
			TestEqual(TEXT("existing stronger wind is left alone"), W->WindSpeed, 900.0f);

			W->SetWeather(EUWWeatherType::Clear, 1.0f, 0.0f);
			TestEqual(TEXT("clear always stills the air"), W->WindSpeed, 0.0f);
		});
	});

	// ==================================================================== day/night
	Describe(TEXT("DayNightCycle"), [this]()
	{
		It(TEXT("starts at StartTimeOfDay"), [this]()
		{
			AUWDayNightCycle* C = SpawnCycle(0.3f);
			if (!TestNotNull(TEXT("spawned"), C)) { return; }
			TestEqual(TEXT("time applied by BeginPlay"), C->GetTimeOfDay(), 0.3f, 0.0001f);
		});

		It(TEXT("formats the clock"), [this]()
		{
			AUWDayNightCycle* C = SpawnCycle(0.0f);
			if (!C) { return; }

			TestEqual(TEXT("midnight"), C->GetFormattedTime(), FString(TEXT("00:00")));
			C->SetTimeOfDay(0.25f);
			TestEqual(TEXT("sunrise"), C->GetFormattedTime(), FString(TEXT("06:00")));
			C->SetTimeOfDay(0.5f);
			TestEqual(TEXT("noon"), C->GetFormattedTime(), FString(TEXT("12:00")));
			C->SetTimeOfDay(0.75f);
			TestEqual(TEXT("sunset"), C->GetFormattedTime(), FString(TEXT("18:00")));
		});

		It(TEXT("wraps a time outside 0..1"), [this]()
		{
			AUWDayNightCycle* C = SpawnCycle(0.5f);
			if (!C) { return; }

			C->SetTimeOfDay(1.25f);
			TestEqual(TEXT("1.25 is quarter past midnight"), C->GetTimeOfDay(), 0.25f, 0.0001f);

			C->SetTimeOfDay(3.5f);
			TestEqual(TEXT("and three and a half days is noon"), C->GetTimeOfDay(), 0.5f, 0.0001f);
		});

		It(TEXT("names the parts of the day"), [this]()
		{
			AUWDayNightCycle* C = SpawnCycle(0.5f);
			if (!C) { return; }

			// Defaults: sunrise 0.25, sunset 0.75, transition band 0.04.
			C->SetTimeOfDay(0.0f);
			TestTrue(TEXT("midnight is night"), C->IsNight());
			TestFalse(TEXT("midnight is not day"), C->IsDay());

			C->SetTimeOfDay(0.5f);
			TestTrue(TEXT("noon is day"), C->IsDay());
			TestFalse(TEXT("noon is not night"), C->IsNight());

			C->SetTimeOfDay(0.26f);
			TestTrue(TEXT("just after sunrise is dawn"), C->IsDawn());

			C->SetTimeOfDay(0.74f);
			TestTrue(TEXT("just before sunset is dusk"), C->IsDusk());
			TestFalse(TEXT("dusk is not plain day"), C->IsDay());
		});

		It(TEXT("advances time in proportion to DayLengthMinutes and TimeScale"), [this]()
		{
			AUWDayNightCycle* C = SpawnCycle(0.0f);
			if (!C) { return; }

			C->DayLengthMinutes = 1.0f; // a 60-second day
			TickActor(C, 6.0f);         // a tenth of it
			TestEqual(TEXT("a tenth of a day passed"), C->GetTimeOfDay(), 0.1f, 0.0001f);

			C->SetTimeScale(2.0f);
			TickActor(C, 6.0f);         // twice as fast
			TestEqual(TEXT("twice as much again"), C->GetTimeOfDay(), 0.3f, 0.0001f);

			C->SetTimeScale(-5.0f);
			TestEqual(TEXT("a negative scale is refused, not reversed"), C->TimeScale, 0.0f);
		});

		It(TEXT("stays put while paused"), [this]()
		{
			AUWDayNightCycle* C = SpawnCycle(0.4f);
			if (!C) { return; }
			C->DayLengthMinutes = 1.0f;

			C->PauseCycle();
			TickActor(C, 30.0f);
			TestEqual(TEXT("still 0.4"), C->GetTimeOfDay(), 0.4f, 0.0001f);

			C->ResumeCycle();
			TickActor(C, 6.0f);
			TestEqual(TEXT("moving again"), C->GetTimeOfDay(), 0.5f, 0.0001f);
		});

		It(TEXT("survives a step longer than a whole day"), [this]()
		{
			AUWDayNightCycle* C = SpawnCycle(0.1f);
			if (!C) { return; }

			// A 60-second day, 300x speed, one 1-second frame: five whole days in a single
			// tick. A hitch, a long load, or a fast-forward feature produce exactly this, and
			// the time of day must still be a time of day afterwards.
			C->DayLengthMinutes = 1.0f;
			C->SetTimeScale(300.0f);
			TickActor(C, 1.0f);

			const float T = C->GetTimeOfDay();
			TestTrue(FString::Printf(TEXT("time stays inside 0..1 (was %.4f)"), T),
				T >= 0.0f && T < 1.0f);
			TestEqual(TEXT("0.1 plus five whole days is still 0.1"), T, 0.1f, 0.0001f);
		});

		It(TEXT("fades the sun in across the whole dawn band"), [this]()
		{
			AUWDayNightCycle* C = SpawnCycle(0.5f);
			if (!C) { return; }

			// Dawn runs from sunrise - band (0.21) to sunrise + band (0.29). Across it the sun
			// must rise from nothing to full strength as a straight ramp. A step anywhere in
			// here is a light that pops on in the middle of the sunrise.
			C->SetTimeOfDay(0.21f);
			TestEqual(TEXT("dark at the start of dawn"), SunFactorOf(C), 0.0f, 0.02f);

			C->SetTimeOfDay(0.23f);
			TestEqual(TEXT("a quarter lit a quarter of the way in"), SunFactorOf(C), 0.25f, 0.03f);

			C->SetTimeOfDay(0.25f);
			TestEqual(TEXT("half lit at sunrise itself"), SunFactorOf(C), 0.5f, 0.03f);

			C->SetTimeOfDay(0.27f);
			TestEqual(TEXT("three quarters lit"), SunFactorOf(C), 0.75f, 0.03f);

			C->SetTimeOfDay(0.29f);
			TestEqual(TEXT("fully lit when dawn ends"), SunFactorOf(C), 1.0f, 0.02f);

			// Monotone, sampled across the band: no sample may be darker than the one before.
			float Previous = -1.0f;
			for (int32 i = 0; i <= 16; ++i)
			{
				const float T = 0.21f + (0.08f * static_cast<float>(i) / 16.0f);
				C->SetTimeOfDay(T);
				const float F = SunFactorOf(C);
				TestTrue(FString::Printf(TEXT("sun never dims during dawn (t=%.4f, %.3f -> %.3f)"),
					T, Previous, F), F >= Previous - 0.001f);
				Previous = F;
			}
		});

		It(TEXT("fades the sun out across the whole dusk band"), [this]()
		{
			AUWDayNightCycle* C = SpawnCycle(0.5f);
			if (!C) { return; }

			C->SetTimeOfDay(0.71f);
			TestEqual(TEXT("fully lit when dusk begins"), SunFactorOf(C), 1.0f, 0.02f);

			C->SetTimeOfDay(0.73f);
			TestEqual(TEXT("three quarters lit"), SunFactorOf(C), 0.75f, 0.03f);

			C->SetTimeOfDay(0.75f);
			TestEqual(TEXT("half lit at sunset itself"), SunFactorOf(C), 0.5f, 0.03f);

			C->SetTimeOfDay(0.77f);
			TestEqual(TEXT("a quarter lit"), SunFactorOf(C), 0.25f, 0.03f);

			C->SetTimeOfDay(0.79f);
			TestEqual(TEXT("dark when dusk ends"), SunFactorOf(C), 0.0f, 0.02f);
		});

		It(TEXT("keeps the sun off through the night"), [this]()
		{
			AUWDayNightCycle* C = SpawnCycle(0.5f);
			if (!C) { return; }

			for (const float T : { 0.85f, 0.95f, 0.0f, 0.1f, 0.2f })
			{
				C->SetTimeOfDay(T);
				TestEqual(FString::Printf(TEXT("no sun at t=%.2f"), T), SunFactorOf(C), 0.0f, 0.001f);
				TestFalse(FString::Printf(TEXT("sun light hidden at t=%.2f"), T),
					C->SunLight->GetVisibleFlag());
			}
		});

		It(TEXT("announces nightfall and daybreak once each"), [this]()
		{
			AUWDayNightCycle* C = SpawnCycle(0.7f); // daytime, before sunset
			if (!C) { return; }

			UUWDayNightListener* L = NewObject<UUWDayNightListener>(TestWorld);
			C->OnNightStarted.AddDynamic(L, &UUWDayNightListener::OnNightStarted);
			C->OnDayStarted.AddDynamic(L, &UUWDayNightListener::OnDayStarted);
			C->OnTimeChanged.AddDynamic(L, &UUWDayNightListener::OnTimeChanged);

			C->DayLengthMinutes = 1.0f; // a 60-second day: 1/60 of a day per second

			// Walk from 0.7 past sunset (0.75): one nightfall, no daybreak.
			for (int32 i = 0; i < 6; ++i)
			{
				TickActor(C, 1.0f);
			}
			TestTrue(TEXT("past sunset"), C->GetTimeOfDay() > 0.75f);
			TestEqual(TEXT("night fell once"), L->NightStarted, 1);
			TestEqual(TEXT("and day did not break"), L->DayStarted, 0);
			TestEqual(TEXT("time was reported every tick"), L->TimeChanged, 6);

			// Walk on past the next sunrise (0.25): one daybreak, and still one nightfall.
			for (int32 i = 0; i < 32; ++i)
			{
				TickActor(C, 1.0f);
			}
			TestFalse(TEXT("no longer night"), C->IsNight());
			TestEqual(TEXT("day broke once"), L->DayStarted, 1);
			TestEqual(TEXT("and night fell only that once"), L->NightStarted, 1);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
