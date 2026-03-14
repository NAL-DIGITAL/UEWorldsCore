// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UWCalendarSubsystem.generated.h"

class AUWDayNightCycle;

// ========== Enums ==========

UENUM(BlueprintType)
enum class EUWSeason : uint8
{
	Spring  UMETA(DisplayName = "Spring"),
	Summer  UMETA(DisplayName = "Summer"),
	Autumn  UMETA(DisplayName = "Autumn"),
	Winter  UMETA(DisplayName = "Winter")
};

// ========== Structs ==========

/**
 * Calendar date in the game world.
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWCalendarDate
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Calendar")
	int32 Year = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Calendar")
	int32 Month = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Calendar")
	int32 Day = 1;

	/** Day of week index (0-based, index into DayNames array) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Calendar")
	int32 DayOfWeek = 0;

	bool operator==(const FUWCalendarDate& Other) const
	{
		return Year == Other.Year && Month == Other.Month && Day == Other.Day;
	}

	bool operator!=(const FUWCalendarDate& Other) const
	{
		return !(*this == Other);
	}
};

/**
 * Calendar time derived from the DayNightCycle's 0-1 time value.
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWCalendarTime
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "UW Calendar")
	int32 Hour = 0;

	UPROPERTY(BlueprintReadOnly, Category = "UW Calendar")
	int32 Minute = 0;
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWDateChangedDelegate, const FUWCalendarDate&, OldDate, const FUWCalendarDate&, NewDate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSeasonChangedDelegate, EUWSeason, OldSeason, EUWSeason, NewSeason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWNewMonthDelegate, int32, NewMonth, int32, NewYear);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWNewYearDelegate, int32, NewYear);

// ========== Subsystem ==========

/**
 * UWCalendarSubsystem - World subsystem extending the DayNightCycle with date and calendar tracking.
 * Reads time from AUWDayNightCycle if present in the world, automatically advances the date
 * when the day cycles, and provides season, named days/months, and formatted date output.
 *
 * Not replicated directly; reads from the already-replicated AUWDayNightCycle actor.
 * Configurable calendar system supporting any number of days per month, months per year,
 * and custom day/month names for fantasy worlds.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWCalendarSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	// ========== UTickableWorldSubsystem ==========

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	// ========== Configuration ==========

	/** Number of days per month in this calendar system */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Calendar", meta = (ClampMin = "1"))
	int32 DaysPerMonth = 30;

	/** Number of months per year in this calendar system */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Calendar", meta = (ClampMin = "1"))
	int32 MonthsPerYear = 12;

	/** Number of days in a week (for DayOfWeek cycling) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Calendar", meta = (ClampMin = "1"))
	int32 DaysPerWeek = 7;

	/** Starting date when the subsystem initializes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Calendar")
	FUWCalendarDate StartDate;

	/**
	 * Named days of the week (index 0 = first day).
	 * If empty, defaults to "Day 1", "Day 2", etc.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Calendar|Names")
	TArray<FText> DayNames;

	/**
	 * Named months of the year (index 0 = month 1).
	 * If empty, defaults to "Month 1", "Month 2", etc.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Calendar|Names")
	TArray<FText> MonthNames;

	/**
	 * Season mapping: which months belong to which season.
	 * Array must have MonthsPerYear entries (index 0 = month 1).
	 * If empty, seasons are divided into equal quarters.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Calendar|Seasons")
	TArray<EUWSeason> MonthToSeason;

	// ========== State ==========

	/** Current calendar date */
	UPROPERTY(BlueprintReadOnly, Category = "UW Environment|Calendar")
	FUWCalendarDate CurrentDate;

	/** Current calendar time (derived from DayNightCycle) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Environment|Calendar")
	FUWCalendarTime CurrentTime;

	/** Current season */
	UPROPERTY(BlueprintReadOnly, Category = "UW Environment|Calendar")
	EUWSeason CurrentSeason = EUWSeason::Spring;

	/** Total number of days elapsed since the start date */
	UPROPERTY(BlueprintReadOnly, Category = "UW Environment|Calendar")
	int32 TotalDaysElapsed = 0;

	// ========== Functions ==========

	/** Get the current season */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Calendar")
	EUWSeason GetSeason() const { return CurrentSeason; }

	/** Get the season name as text */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Calendar")
	FText GetSeasonName() const;

	/** Get the current date */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Calendar")
	FUWCalendarDate GetCurrentDate() const { return CurrentDate; }

	/** Get the current time */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Calendar")
	FUWCalendarTime GetCurrentTime() const { return CurrentTime; }

	/** Get the name of the current day of the week */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Calendar")
	FText GetDayName() const;

	/** Get the name of a specific day index (0-based) */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Calendar")
	FText GetDayNameByIndex(int32 DayIndex) const;

	/** Get the name of the current month */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Calendar")
	FText GetMonthName() const;

	/** Get the name of a specific month (1-based) */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Calendar")
	FText GetMonthNameByIndex(int32 MonthIndex) const;

	/** Get a formatted date string, e.g. "Day 15, Month 3, Year 1" or named equivalent */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Calendar")
	FString GetFormattedDate() const;

	/** Get a formatted date and time string, e.g. "Day 15, Month 3, Year 1 - 14:30" */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Calendar")
	FString GetFormattedDateTime() const;

	/** Manually set the current date (authority only, for cutscenes or save loading) */
	UFUNCTION(BlueprintCallable, Category = "UW Environment|Calendar")
	void SetDate(const FUWCalendarDate& NewDate);

	/** Advance by a specified number of days */
	UFUNCTION(BlueprintCallable, Category = "UW Environment|Calendar")
	void AdvanceDays(int32 Days);

	/** Get the DayNightCycle actor this subsystem reads from (may be null) */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Calendar")
	AUWDayNightCycle* GetDayNightCycle() const { return CachedDayNightCycle; }

	// ========== Events ==========

	/** Fired when the date changes (new day) */
	UPROPERTY(BlueprintAssignable, Category = "UW Environment|Calendar|Events")
	FUWDateChangedDelegate OnDateChanged;

	/** Fired when the season changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Environment|Calendar|Events")
	FUWSeasonChangedDelegate OnSeasonChanged;

	/** Fired at the start of a new month */
	UPROPERTY(BlueprintAssignable, Category = "UW Environment|Calendar|Events")
	FUWNewMonthDelegate OnNewMonth;

	/** Fired at the start of a new year */
	UPROPERTY(BlueprintAssignable, Category = "UW Environment|Calendar|Events")
	FUWNewYearDelegate OnNewYear;

private:
	/** Cached reference to the DayNightCycle actor in the world */
	UPROPERTY()
	TObjectPtr<AUWDayNightCycle> CachedDayNightCycle = nullptr;

	/** Previous frame's time-of-day to detect day wraps */
	float PreviousTimeOfDay = -1.0f;

	/** Whether we have detected the DayNightCycle at least once */
	bool bDayNightCycleSearched = false;

	/** Find the DayNightCycle actor in the world (cached after first search) */
	void FindDayNightCycle();

	/** Advance one day and handle month/year/season transitions */
	void AdvanceOneDay();

	/** Calculate the season for a given month (1-based) */
	EUWSeason CalculateSeasonForMonth(int32 Month) const;

	/** Update CurrentTime from DayNightCycle's time-of-day value */
	void UpdateTimeFromDayNightCycle();

	/** Initialize default names if arrays are empty */
	void InitializeDefaultNames();

	/** Validate and clamp date values */
	void ValidateDate(FUWCalendarDate& Date) const;
};
