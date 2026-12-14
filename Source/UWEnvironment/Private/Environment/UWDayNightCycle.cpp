// Copyright NALWorlds Team. All Rights Reserved.

#include "Environment/UWDayNightCycle.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Net/UnrealNetwork.h"
#include "UWEnvironment.h"

AUWDayNightCycle::AUWDayNightCycle()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	// Root scene component
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	SunLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("SunLight"));
	SunLight->SetupAttachment(RootComponent);
	SunLight->SetIntensity(10.0f);
	SunLight->SetLightColor(FLinearColor(1.0f, 0.95f, 0.85f));

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetIntensity(1.0f);

	HeightFog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("HeightFog"));
	HeightFog->SetupAttachment(RootComponent);
	HeightFog->SetFogDensity(0.02f);

	CurrentTimeOfDay = 0.25f;
}

void AUWDayNightCycle::BeginPlay()
{
	Super::BeginPlay();

	CurrentTimeOfDay = StartTimeOfDay;
	bWasNight = IsNight();

	// Immediately apply visuals to match start time
	UpdateSun();
	UpdateSkyLight();
	UpdateFog();
}

void AUWDayNightCycle::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (HasAuthority() && !bPauseCycle)
	{
		// Advance time: full cycle = DayLengthMinutes * 60 seconds
		const float CycleSeconds = DayLengthMinutes * 60.0f;
		if (CycleSeconds > 0.0f)
		{
			const float TimeDelta = (DeltaTime * TimeScale) / CycleSeconds;
			CurrentTimeOfDay += TimeDelta;

			// Wrap around. One subtraction is not enough: a hitch, a long load, or a large
			// TimeScale can advance more than a whole day in a single tick, and a value left
			// at >= 1.0 pins IsNight() true for ever (it is both >= SunsetTime and never
			// < SunriseTime again), so the sun never comes back up.
			CurrentTimeOfDay = FMath::Fmod(CurrentTimeOfDay, 1.0f);
			if (CurrentTimeOfDay < 0.0f)
			{
				CurrentTimeOfDay += 1.0f;
			}
		}
	}

	// Update visuals on all machines (replicated value drives clients)
	UpdateSun();
	UpdateSkyLight();
	UpdateFog();

	// Broadcast time changed
	OnTimeChanged.Broadcast(CurrentTimeOfDay);

	// Detect day/night transitions
	const bool bCurrentlyNight = IsNight();
	if (bCurrentlyNight != bWasNight)
	{
		if (bCurrentlyNight)
		{
			OnNightStarted.Broadcast();
			K2_OnNightStarted();
			UE_LOG(LogUWEnvironment, Verbose, TEXT("DayNightCycle: Night started at time %.4f"), CurrentTimeOfDay);
		}
		else
		{
			OnDayStarted.Broadcast();
			K2_OnDayStarted();
			UE_LOG(LogUWEnvironment, Verbose, TEXT("DayNightCycle: Day started at time %.4f"), CurrentTimeOfDay);
		}
		bWasNight = bCurrentlyNight;
	}
}

void AUWDayNightCycle::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWDayNightCycle, CurrentTimeOfDay);
}

void AUWDayNightCycle::OnRep_CurrentTimeOfDay()
{
	// Visuals will be updated in Tick, but we can also force an immediate update
	UpdateSun();
	UpdateSkyLight();
	UpdateFog();
}

void AUWDayNightCycle::SetTimeOfDay(float Time)
{
	if (!HasAuthority())
	{
		UE_LOG(LogUWEnvironment, Warning, TEXT("DayNightCycle: SetTimeOfDay called without authority"));
		return;
	}

	CurrentTimeOfDay = FMath::Fmod(FMath::Max(Time, 0.0f), 1.0f);
	bWasNight = IsNight();

	UpdateSun();
	UpdateSkyLight();
	UpdateFog();

	UE_LOG(LogUWEnvironment, Verbose, TEXT("DayNightCycle: Time set to %.4f (%s)"), CurrentTimeOfDay, *GetFormattedTime());
}

FString AUWDayNightCycle::GetFormattedTime() const
{
	// 0.0 = midnight (00:00), 0.25 = 06:00, 0.5 = 12:00, 0.75 = 18:00
	const float TotalHours = CurrentTimeOfDay * 24.0f;
	const int32 Hours = FMath::FloorToInt32(TotalHours) % 24;
	const int32 Minutes = FMath::FloorToInt32(FMath::Fmod(TotalHours, 1.0f) * 60.0f);
	return FString::Printf(TEXT("%02d:%02d"), Hours, Minutes);
}

bool AUWDayNightCycle::IsNight() const
{
	// Night is between sunset and sunrise (wrapping around midnight)
	if (SunsetTime > SunriseTime)
	{
		return CurrentTimeOfDay >= SunsetTime || CurrentTimeOfDay < SunriseTime;
	}
	// Edge case: sunrise after sunset in time values (shouldn't happen normally)
	return CurrentTimeOfDay >= SunsetTime && CurrentTimeOfDay < SunriseTime;
}

bool AUWDayNightCycle::IsDay() const
{
	return !IsNight() && !IsDawn() && !IsDusk();
}

bool AUWDayNightCycle::IsDusk() const
{
	return CurrentTimeOfDay >= (SunsetTime - TransitionBand) && CurrentTimeOfDay < (SunsetTime + TransitionBand);
}

bool AUWDayNightCycle::IsDawn() const
{
	return CurrentTimeOfDay >= (SunriseTime - TransitionBand) && CurrentTimeOfDay < (SunriseTime + TransitionBand);
}

void AUWDayNightCycle::PauseCycle()
{
	bPauseCycle = true;
	UE_LOG(LogUWEnvironment, Verbose, TEXT("DayNightCycle: Paused"));
}

void AUWDayNightCycle::ResumeCycle()
{
	bPauseCycle = false;
	UE_LOG(LogUWEnvironment, Verbose, TEXT("DayNightCycle: Resumed"));
}

void AUWDayNightCycle::SetTimeScale(float NewTimeScale)
{
	TimeScale = FMath::Max(NewTimeScale, 0.0f);
	UE_LOG(LogUWEnvironment, Verbose, TEXT("DayNightCycle: TimeScale set to %.2f"), TimeScale);
}

float AUWDayNightCycle::GetSunFactor() const
{
	// Returns 0.0 at night, 1.0 during full day, interpolated during dawn/dusk.
	//
	// The transition bands straddle sunrise and sunset, so HALF of each one lies in what
	// IsNight() calls night: dawn is [0.21, 0.29) around a 0.25 sunrise, and night runs up
	// to 0.25. An early `if (IsNight()) return 0` therefore flattened [0.21, 0.25) and
	// [0.75, 0.79) to zero and the sun jumped straight to half strength at sunrise and
	// snapped off at sunset - two visible discontinuities a day. The bands are evaluated
	// on their own; full sun is only what lies strictly between them.
	const float DawnStart = SunriseTime - TransitionBand;
	const float DawnEnd = SunriseTime + TransitionBand;
	const float DuskStart = SunsetTime - TransitionBand;
	const float DuskEnd = SunsetTime + TransitionBand;

	// Dawn fade-in
	if (CurrentTimeOfDay >= DawnStart && CurrentTimeOfDay < DawnEnd)
	{
		const float Width = FMath::Max(DawnEnd - DawnStart, UE_KINDA_SMALL_NUMBER);
		return FMath::Clamp((CurrentTimeOfDay - DawnStart) / Width, 0.0f, 1.0f);
	}

	// Dusk fade-out
	if (CurrentTimeOfDay >= DuskStart && CurrentTimeOfDay < DuskEnd)
	{
		const float Width = FMath::Max(DuskEnd - DuskStart, UE_KINDA_SMALL_NUMBER);
		return FMath::Clamp(1.0f - (CurrentTimeOfDay - DuskStart) / Width, 0.0f, 1.0f);
	}

	// Full sun between the bands, none outside them.
	return (CurrentTimeOfDay >= DawnEnd && CurrentTimeOfDay < DuskStart) ? 1.0f : 0.0f;
}

void AUWDayNightCycle::UpdateSun()
{
	if (!SunLight)
	{
		return;
	}

	// Sun pitch: 0.25 (sunrise) = horizon (0), 0.5 (noon) = overhead (-90), 0.75 (sunset) = horizon (0 on other side)
	// Pitch = CurrentTimeOfDay * 360 - 90 maps so that 0.25 => 0 degrees, 0.5 => 90 degrees
	const float SunPitch = CurrentTimeOfDay * 360.0f - 90.0f;
	SunLight->SetWorldRotation(FRotator(SunPitch, 0.0f, 0.0f));

	const float SunFactor = GetSunFactor();

	// Sun intensity: strong at noon, dim at dawn/dusk, off at night
	const float MaxSunIntensity = 10.0f;
	const float MinSunIntensity = 0.5f;
	SunLight->SetIntensity(FMath::Lerp(0.0f, MaxSunIntensity, SunFactor));

	// Sun color: white-yellow at noon, warm orange at dawn/dusk
	if (SunFactor > 0.0f)
	{
		// When sun factor is low (dawn/dusk), shift toward orange
		const FLinearColor NoonColor(1.0f, 0.95f, 0.85f);
		const FLinearColor DawnDuskColor(1.0f, 0.6f, 0.3f);
		// Use a curve: factor^0.5 so color shifts more dramatically near horizon
		const float ColorBlend = FMath::Pow(SunFactor, 0.5f);
		const FLinearColor SunColor = FMath::Lerp(DawnDuskColor, NoonColor, ColorBlend);
		SunLight->SetLightColor(SunColor);
	}

	// Disable sun light entirely at night to save rendering cost
	SunLight->SetVisibility(SunFactor > 0.001f);
}

void AUWDayNightCycle::UpdateSkyLight()
{
	if (!SkyLight)
	{
		return;
	}

	const float SunFactor = GetSunFactor();

	// Skylight intensity: full during day, reduced at night
	const float DayIntensity = 1.0f;
	const float NightIntensity = 0.15f;
	SkyLight->SetIntensity(FMath::Lerp(NightIntensity, DayIntensity, SunFactor));
}

void AUWDayNightCycle::UpdateFog()
{
	if (!HeightFog)
	{
		return;
	}

	const float SunFactor = GetSunFactor();

	// Higher fog at dawn/dusk, normal during day, slightly higher at night
	const float DayFogDensity = 0.02f;
	const float NightFogDensity = 0.04f;
	const float DawnDuskFogDensity = 0.06f;

	float TargetDensity;
	if (IsDawn() || IsDusk())
	{
		TargetDensity = DawnDuskFogDensity;
	}
	else if (IsNight())
	{
		TargetDensity = NightFogDensity;
	}
	else
	{
		TargetDensity = DayFogDensity;
	}

	// Smooth transition
	const float CurrentDensity = HeightFog->FogDensity;
	const float NewDensity = FMath::FInterpTo(CurrentDensity, TargetDensity, GetWorld()->GetDeltaSeconds(), 2.0f);
	HeightFog->SetFogDensity(NewDensity);
}
