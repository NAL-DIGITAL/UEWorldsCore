// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UWWeatherSubsystem.generated.h"

class AExponentialHeightFog;
class APostProcessVolume;

UENUM(BlueprintType)
enum class EUWWeatherType : uint8
{
	Clear       UMETA(DisplayName = "Clear"),
	Cloudy      UMETA(DisplayName = "Cloudy"),
	Rain        UMETA(DisplayName = "Rain"),
	HeavyRain   UMETA(DisplayName = "Heavy Rain"),
	Snow        UMETA(DisplayName = "Snow"),
	Fog         UMETA(DisplayName = "Fog"),
	Storm       UMETA(DisplayName = "Storm"),
	Sandstorm   UMETA(DisplayName = "Sandstorm")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWWeatherChangedDelegate, EUWWeatherType, OldWeather, EUWWeatherType, NewWeather);

/**
 * UWWeatherSubsystem - Tickable world subsystem for weather state and transitions.
 * Manages weather type, intensity, wind, and temperature.
 * Not replicated directly; game mode or authority actor should call SetWeather via RPC.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWWeatherSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	// ========== UTickableWorldSubsystem ==========

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	// ========== State ==========

	/** Current weather type */
	UPROPERTY(BlueprintReadOnly, Category = "UW Environment|Weather")
	EUWWeatherType CurrentWeather = EUWWeatherType::Clear;

	/** Current weather intensity (0-1, interpolated during transition) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Environment|Weather")
	float WeatherIntensity = 0.0f;

	/** Duration of weather transitions in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Weather", meta = (ClampMin = "0.0"))
	float TransitionDuration = 5.0f;

	/** Current wind speed */
	UPROPERTY(BlueprintReadOnly, Category = "UW Environment|Weather")
	float WindSpeed = 0.0f;

	/** Current wind direction (normalized) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Environment|Weather")
	FVector WindDirection = FVector(1.0f, 0.0f, 0.0f);

	/** Current temperature in Celsius */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Weather")
	float Temperature = 20.0f;

	// ========== Soft References to World Actors ==========

	/** Optional fog actor to control density during weather changes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Weather|References")
	TSoftObjectPtr<AExponentialHeightFog> FogActor;

	/** Optional post-process volume for weather effects */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Weather|References")
	TSoftObjectPtr<APostProcessVolume> PostProcessActor;

	// ========== Functions ==========

	/** Set weather with intensity and transition time */
	UFUNCTION(BlueprintCallable, Category = "UW Environment|Weather")
	void SetWeather(EUWWeatherType NewWeather, float Intensity = 1.0f, float TransitionTime = -1.0f);

	/** Get the current weather type */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Weather")
	EUWWeatherType GetCurrentWeather() const { return CurrentWeather; }

	/** Get current weather intensity (0-1) */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Weather")
	float GetWeatherIntensity() const { return WeatherIntensity; }

	/** Set wind speed and direction */
	UFUNCTION(BlueprintCallable, Category = "UW Environment|Weather")
	void SetWind(float Speed, FVector Direction);

	/** Get combined wind velocity (Speed * Direction) */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Weather")
	FVector GetWindVelocity() const { return WindDirection * WindSpeed; }

	/** Is it raining (Rain or HeavyRain)? */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Weather")
	bool IsRaining() const;

	/** Is it snowing? */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Weather")
	bool IsSnowing() const;

	/** Is there a storm or sandstorm? */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Weather")
	bool IsStormy() const;

	// ========== Events ==========

	/** Fired when weather type changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Environment|Weather|Events")
	FUWWeatherChangedDelegate OnWeatherChanged;

private:
	/** Target intensity for transition interpolation */
	float TargetIntensity = 0.0f;

	/** Remaining transition time */
	float TransitionTimeRemaining = 0.0f;

	/** Total transition time for current transition */
	float CurrentTransitionTotal = 0.0f;

	/** Intensity at the start of the transition */
	float TransitionStartIntensity = 0.0f;

	/** Whether a transition is active */
	bool bIsTransitioning = false;

	/** Apply weather effects to referenced actors (fog, post-process) */
	void ApplyWeatherEffects();

	/** Get recommended fog density for current weather */
	float GetFogDensityForWeather() const;
};
