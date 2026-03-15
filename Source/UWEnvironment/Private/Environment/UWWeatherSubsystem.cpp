// Copyright NALWorlds Team. All Rights Reserved.

#include "Environment/UWWeatherSubsystem.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "UEWorldsGameplay.h"

void UUWWeatherSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	UE_LOG(LogUWEnvironment, Verbose, TEXT("WeatherSubsystem: Initialized"));
}

void UUWWeatherSubsystem::Deinitialize()
{
	Super::Deinitialize();

	UE_LOG(LogUWEnvironment, Verbose, TEXT("WeatherSubsystem: Deinitialized"));
}

void UUWWeatherSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bIsTransitioning)
	{
		return;
	}

	TransitionTimeRemaining -= DeltaTime;

	if (TransitionTimeRemaining <= 0.0f)
	{
		// Transition complete
		WeatherIntensity = TargetIntensity;
		bIsTransitioning = false;
	}
	else
	{
		// Lerp intensity based on elapsed fraction
		const float Alpha = 1.0f - (TransitionTimeRemaining / CurrentTransitionTotal);
		WeatherIntensity = FMath::Lerp(TransitionStartIntensity, TargetIntensity, FMath::SmoothStep(0.0f, 1.0f, Alpha));
	}

	ApplyWeatherEffects();
}

TStatId UUWWeatherSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWWeatherSubsystem, STATGROUP_Tickables);
}

void UUWWeatherSubsystem::SetWeather(EUWWeatherType NewWeather, float Intensity, float TransitionTime)
{
	const EUWWeatherType OldWeather = CurrentWeather;
	CurrentWeather = NewWeather;

	const float EffectiveTransitionTime = (TransitionTime >= 0.0f) ? TransitionTime : TransitionDuration;

	if (EffectiveTransitionTime <= 0.0f)
	{
		// Instant transition
		WeatherIntensity = FMath::Clamp(Intensity, 0.0f, 1.0f);
		bIsTransitioning = false;
	}
	else
	{
		// Start interpolation
		TransitionStartIntensity = WeatherIntensity;
		TargetIntensity = FMath::Clamp(Intensity, 0.0f, 1.0f);
		TransitionTimeRemaining = EffectiveTransitionTime;
		CurrentTransitionTotal = EffectiveTransitionTime;
		bIsTransitioning = true;
	}

	if (OldWeather != NewWeather)
	{
		OnWeatherChanged.Broadcast(OldWeather, NewWeather);

		UE_LOG(LogUWEnvironment, Log, TEXT("WeatherSubsystem: Weather changed from %s to %s (intensity=%.2f, transition=%.1fs)"),
			*UEnum::GetValueAsString(OldWeather),
			*UEnum::GetValueAsString(NewWeather),
			Intensity, EffectiveTransitionTime);
	}

	// Set wind automatically for storm types
	switch (NewWeather)
	{
	case EUWWeatherType::Storm:
		if (WindSpeed < 500.0f)
		{
			SetWind(800.0f * Intensity, WindDirection);
		}
		break;
	case EUWWeatherType::Sandstorm:
		if (WindSpeed < 400.0f)
		{
			SetWind(600.0f * Intensity, WindDirection);
		}
		break;
	case EUWWeatherType::HeavyRain:
		if (WindSpeed < 200.0f)
		{
			SetWind(300.0f * Intensity, WindDirection);
		}
		break;
	case EUWWeatherType::Clear:
		SetWind(0.0f, WindDirection);
		break;
	default:
		break;
	}

	ApplyWeatherEffects();
}

void UUWWeatherSubsystem::SetWind(float Speed, FVector Direction)
{
	WindSpeed = FMath::Max(Speed, 0.0f);
	WindDirection = Direction.GetSafeNormal();
	if (WindDirection.IsNearlyZero())
	{
		WindDirection = FVector(1.0f, 0.0f, 0.0f);
	}
}

bool UUWWeatherSubsystem::IsRaining() const
{
	return CurrentWeather == EUWWeatherType::Rain || CurrentWeather == EUWWeatherType::HeavyRain;
}

bool UUWWeatherSubsystem::IsSnowing() const
{
	return CurrentWeather == EUWWeatherType::Snow;
}

bool UUWWeatherSubsystem::IsStormy() const
{
	return CurrentWeather == EUWWeatherType::Storm || CurrentWeather == EUWWeatherType::Sandstorm;
}

void UUWWeatherSubsystem::ApplyWeatherEffects()
{
	// Update fog actor if referenced
	if (AExponentialHeightFog* Fog = FogActor.Get())
	{
		if (UExponentialHeightFogComponent* FogComp = Fog->GetComponent())
		{
			const float TargetDensity = GetFogDensityForWeather();
			FogComp->SetFogDensity(TargetDensity);
		}
	}

	// Post-process effects could be driven here (desaturation for storms, etc.)
	// Left as soft pointer reference for Blueprint subclasses to leverage
}

float UUWWeatherSubsystem::GetFogDensityForWeather() const
{
	const float BaseDensity = 0.02f;

	switch (CurrentWeather)
	{
	case EUWWeatherType::Clear:
		return BaseDensity * 0.5f;

	case EUWWeatherType::Cloudy:
		return BaseDensity * FMath::Lerp(1.0f, 1.5f, WeatherIntensity);

	case EUWWeatherType::Rain:
		return BaseDensity * FMath::Lerp(1.0f, 3.0f, WeatherIntensity);

	case EUWWeatherType::HeavyRain:
		return BaseDensity * FMath::Lerp(2.0f, 5.0f, WeatherIntensity);

	case EUWWeatherType::Snow:
		return BaseDensity * FMath::Lerp(1.5f, 4.0f, WeatherIntensity);

	case EUWWeatherType::Fog:
		return BaseDensity * FMath::Lerp(3.0f, 10.0f, WeatherIntensity);

	case EUWWeatherType::Storm:
		return BaseDensity * FMath::Lerp(2.0f, 6.0f, WeatherIntensity);

	case EUWWeatherType::Sandstorm:
		return BaseDensity * FMath::Lerp(3.0f, 8.0f, WeatherIntensity);

	default:
		return BaseDensity;
	}
}
