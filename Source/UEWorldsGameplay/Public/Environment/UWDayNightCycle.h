// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UWDayNightCycle.generated.h"

class UDirectionalLightComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWTimeChangedDelegate, float, NewTime);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWDayNightTransitionDelegate);

/**
 * UWDayNightCycle - Server-authoritative day/night cycle system.
 * Controls sun direction, sky lighting, and fog based on a 0-1 time-of-day value.
 * Replicates CurrentTimeOfDay so all clients stay synchronized.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWDayNightCycle : public AActor
{
	GENERATED_BODY()

public:
	AUWDayNightCycle();

	// ========== Components ==========

	/** Directional light acting as the sun */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UDirectionalLightComponent> SunLight;

	/** Ambient sky light */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USkyLightComponent> SkyLight;

	/** Optional height fog for atmosphere */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UExponentialHeightFogComponent> HeightFog;

	// ========== Configuration ==========

	/** Real-time minutes for a full day cycle */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Environment|DayNight", meta = (ClampMin = "0.1"))
	float DayLengthMinutes = 20.0f;

	/** Starting time of day (0-1, 0.25 = 6AM sunrise) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Environment|DayNight", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StartTimeOfDay = 0.25f;

	/** Time of day for sunrise (0-1) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Environment|DayNight", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SunriseTime = 0.25f;

	/** Time of day for sunset (0-1) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Environment|DayNight", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SunsetTime = 0.75f;

	/** Whether the cycle is paused */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Environment|DayNight")
	bool bPauseCycle = false;

	/** Speed multiplier for cycle progression */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Environment|DayNight", meta = (ClampMin = "0.0"))
	float TimeScale = 1.0f;

	// ========== State ==========

	/** Current time of day (0.0 - 1.0, replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentTimeOfDay, BlueprintReadOnly, Category = "UW Environment|DayNight")
	float CurrentTimeOfDay;

	// ========== Functions ==========

	/** Set the time of day (authority only) */
	UFUNCTION(BlueprintCallable, Category = "UW Environment|DayNight")
	void SetTimeOfDay(float Time);

	/** Get current time of day (0-1) */
	UFUNCTION(BlueprintPure, Category = "UW Environment|DayNight")
	float GetTimeOfDay() const { return CurrentTimeOfDay; }

	/** Get time formatted as "HH:MM" string */
	UFUNCTION(BlueprintPure, Category = "UW Environment|DayNight")
	FString GetFormattedTime() const;

	/** Is it currently nighttime? */
	UFUNCTION(BlueprintPure, Category = "UW Environment|DayNight")
	bool IsNight() const;

	/** Is it currently daytime? */
	UFUNCTION(BlueprintPure, Category = "UW Environment|DayNight")
	bool IsDay() const;

	/** Is it currently dusk? (sunset transition period) */
	UFUNCTION(BlueprintPure, Category = "UW Environment|DayNight")
	bool IsDusk() const;

	/** Is it currently dawn? (sunrise transition period) */
	UFUNCTION(BlueprintPure, Category = "UW Environment|DayNight")
	bool IsDawn() const;

	/** Pause the day/night cycle */
	UFUNCTION(BlueprintCallable, Category = "UW Environment|DayNight")
	void PauseCycle();

	/** Resume the day/night cycle */
	UFUNCTION(BlueprintCallable, Category = "UW Environment|DayNight")
	void ResumeCycle();

	/** Set the time scale multiplier */
	UFUNCTION(BlueprintCallable, Category = "UW Environment|DayNight")
	void SetTimeScale(float NewTimeScale);

	// ========== Events ==========

	/** Fired every tick as time changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Environment|DayNight|Events")
	FUWTimeChangedDelegate OnTimeChanged;

	/** Fired when day begins (sunrise threshold crossed) */
	UPROPERTY(BlueprintAssignable, Category = "UW Environment|DayNight|Events")
	FUWDayNightTransitionDelegate OnDayStarted;

	/** Fired when night begins (sunset threshold crossed) */
	UPROPERTY(BlueprintAssignable, Category = "UW Environment|DayNight|Events")
	FUWDayNightTransitionDelegate OnNightStarted;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event when day starts */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Environment|DayNight|Events", meta = (DisplayName = "On Day Started"))
	void K2_OnDayStarted();

	/** Blueprint event when night starts */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Environment|DayNight|Events", meta = (DisplayName = "On Night Started"))
	void K2_OnNightStarted();

	UFUNCTION()
	void OnRep_CurrentTimeOfDay();

private:
	/** Whether it was night on the previous tick (for transition detection) */
	bool bWasNight = false;

	/** Width of dawn/dusk transition bands in time units */
	static constexpr float TransitionBand = 0.04f;

	/** Update sun rotation and intensity based on time */
	void UpdateSun();

	/** Update skylight based on time */
	void UpdateSkyLight();

	/** Update fog density based on time */
	void UpdateFog();

	/** Get a 0-1 sun factor: 0 at night, 1 at noon, interpolated at dawn/dusk */
	float GetSunFactor() const;
};
