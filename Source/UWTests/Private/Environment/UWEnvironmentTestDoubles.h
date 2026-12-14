// Copyright NALWorlds Team. All Rights Reserved.
//
// Listeners for the UWEnvironment specs. BlueprintAssignable delegates are DYNAMIC multicast,
// so they can only bind a UFUNCTION on a UObject - AddLambda does not compile, and a UCLASS
// produced inside a .cpp by a macro is invisible to UHT. Hence a real header.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Environment/UWWeatherSubsystem.h"
#include "Environment/UWCalendarSubsystem.h"
#include "UWEnvironmentTestDoubles.generated.h"

/** Counts OnWeatherChanged broadcasts and remembers the last pair. */
UCLASS()
class UUWWeatherChangeListener : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY()
	int32 CallCount = 0;

	UPROPERTY()
	EUWWeatherType LastOld = EUWWeatherType::Clear;

	UPROPERTY()
	EUWWeatherType LastNew = EUWWeatherType::Clear;

	UFUNCTION()
	void OnWeatherChanged(EUWWeatherType OldWeather, EUWWeatherType NewWeather)
	{
		++CallCount;
		LastOld = OldWeather;
		LastNew = NewWeather;
	}
};

/** Counts day/night transition broadcasts. */
UCLASS()
class UUWDayNightListener : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY()
	int32 DayStarted = 0;

	UPROPERTY()
	int32 NightStarted = 0;

	UPROPERTY()
	int32 TimeChanged = 0;

	UPROPERTY()
	float LastTime = -1.f;

	UFUNCTION()
	void OnDayStarted() { ++DayStarted; }

	UFUNCTION()
	void OnNightStarted() { ++NightStarted; }

	UFUNCTION()
	void OnTimeChanged(float NewTime) { ++TimeChanged; LastTime = NewTime; }
};

/** Counts calendar broadcasts and remembers the last payload of each. */
UCLASS()
class UUWCalendarListener : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY()
	int32 DateChanged = 0;

	UPROPERTY()
	int32 SeasonChanged = 0;

	UPROPERTY()
	int32 NewMonth = 0;

	UPROPERTY()
	int32 NewYear = 0;

	UPROPERTY()
	FUWCalendarDate LastOldDate;

	UPROPERTY()
	FUWCalendarDate LastNewDate;

	UPROPERTY()
	EUWSeason LastOldSeason = EUWSeason::Spring;

	UPROPERTY()
	EUWSeason LastNewSeason = EUWSeason::Spring;

	UPROPERTY()
	int32 LastMonthValue = 0;

	UPROPERTY()
	int32 LastYearValue = 0;

	UFUNCTION()
	void OnDateChanged(const FUWCalendarDate& OldDate, const FUWCalendarDate& NewDate)
	{
		++DateChanged;
		LastOldDate = OldDate;
		LastNewDate = NewDate;
	}

	UFUNCTION()
	void OnSeasonChanged(EUWSeason OldSeason, EUWSeason NewSeason)
	{
		++SeasonChanged;
		LastOldSeason = OldSeason;
		LastNewSeason = NewSeason;
	}

	UFUNCTION()
	void OnNewMonth(int32 InMonth, int32 InYear)
	{
		++NewMonth;
		LastMonthValue = InMonth;
		LastYearValue = InYear;
	}

	UFUNCTION()
	void OnNewYear(int32 InYear)
	{
		++NewYear;
		LastYearValue = InYear;
	}
};
