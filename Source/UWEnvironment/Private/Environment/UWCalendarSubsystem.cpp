// Copyright NALWorlds Team. All Rights Reserved.

#include "Environment/UWCalendarSubsystem.h"
#include "Environment/UWDayNightCycle.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "UEWorldsGameplay.h"

// ========== UTickableWorldSubsystem ==========

void UUWCalendarSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	InitializeDefaultNames();

	// Apply starting date
	CurrentDate = StartDate;
	ValidateDate(CurrentDate);

	// Calculate initial season
	CurrentSeason = CalculateSeasonForMonth(CurrentDate.Month);

	UE_LOG(LogUWEnvironment, Verbose, TEXT("CalendarSubsystem: Initialized at %s"), *GetFormattedDate());
}

void UUWCalendarSubsystem::Deinitialize()
{
	CachedDayNightCycle = nullptr;

	UE_LOG(LogUWEnvironment, Verbose, TEXT("CalendarSubsystem: Deinitialized"));

	Super::Deinitialize();
}

void UUWCalendarSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Find DayNightCycle if we haven't yet
	if (!bDayNightCycleSearched)
	{
		FindDayNightCycle();
	}

	// If we lost our reference (destroyed/level change), try again
	if (!CachedDayNightCycle)
	{
		bDayNightCycleSearched = false;
		return;
	}

	// Update time from DayNightCycle
	UpdateTimeFromDayNightCycle();

	// Detect day wrap: time of day decreased means a new day has started
	const float CurrentTimeOfDay = CachedDayNightCycle->GetTimeOfDay();

	if (PreviousTimeOfDay >= 0.0f && CurrentTimeOfDay < PreviousTimeOfDay)
	{
		// The time wrapped around — we've crossed midnight
		// Only advance if the difference is significant (avoid float jitter)
		const float Diff = PreviousTimeOfDay - CurrentTimeOfDay;
		if (Diff > 0.5f)
		{
			AdvanceOneDay();
		}
	}

	PreviousTimeOfDay = CurrentTimeOfDay;
}

TStatId UUWCalendarSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWCalendarSubsystem, STATGROUP_Tickables);
}

// ========== Name Queries ==========

FText UUWCalendarSubsystem::GetSeasonName() const
{
	switch (CurrentSeason)
	{
	case EUWSeason::Spring: return FText::FromString(TEXT("Spring"));
	case EUWSeason::Summer: return FText::FromString(TEXT("Summer"));
	case EUWSeason::Autumn: return FText::FromString(TEXT("Autumn"));
	case EUWSeason::Winter: return FText::FromString(TEXT("Winter"));
	default: return FText::FromString(TEXT("Unknown"));
	}
}

FText UUWCalendarSubsystem::GetDayName() const
{
	return GetDayNameByIndex(CurrentDate.DayOfWeek);
}

FText UUWCalendarSubsystem::GetDayNameByIndex(int32 DayIndex) const
{
	if (DayNames.IsValidIndex(DayIndex))
	{
		return DayNames[DayIndex];
	}
	return FText::FromString(FString::Printf(TEXT("Day %d"), DayIndex + 1));
}

FText UUWCalendarSubsystem::GetMonthName() const
{
	return GetMonthNameByIndex(CurrentDate.Month);
}

FText UUWCalendarSubsystem::GetMonthNameByIndex(int32 MonthIndex) const
{
	// MonthIndex is 1-based, array is 0-based
	const int32 ArrayIndex = MonthIndex - 1;
	if (MonthNames.IsValidIndex(ArrayIndex))
	{
		return MonthNames[ArrayIndex];
	}
	return FText::FromString(FString::Printf(TEXT("Month %d"), MonthIndex));
}

// ========== Formatted Output ==========

FString UUWCalendarSubsystem::GetFormattedDate() const
{
	const FText DayText = GetDayName();
	const FText MonthText = GetMonthName();

	return FString::Printf(TEXT("%s, %d %s, Year %d"),
		*DayText.ToString(),
		CurrentDate.Day,
		*MonthText.ToString(),
		CurrentDate.Year);
}

FString UUWCalendarSubsystem::GetFormattedDateTime() const
{
	return FString::Printf(TEXT("%s - %02d:%02d"),
		*GetFormattedDate(),
		CurrentTime.Hour,
		CurrentTime.Minute);
}

// ========== Date Manipulation ==========

void UUWCalendarSubsystem::SetDate(const FUWCalendarDate& NewDate)
{
	const FUWCalendarDate OldDate = CurrentDate;
	CurrentDate = NewDate;
	ValidateDate(CurrentDate);

	// Recalculate season
	const EUWSeason OldSeason = CurrentSeason;
	CurrentSeason = CalculateSeasonForMonth(CurrentDate.Month);

	if (OldDate != CurrentDate)
	{
		OnDateChanged.Broadcast(OldDate, CurrentDate);

		UE_LOG(LogUWEnvironment, Log, TEXT("CalendarSubsystem: Date set to %s"), *GetFormattedDate());
	}

	if (OldSeason != CurrentSeason)
	{
		OnSeasonChanged.Broadcast(OldSeason, CurrentSeason);

		UE_LOG(LogUWEnvironment, Log, TEXT("CalendarSubsystem: Season changed to %s"), *GetSeasonName().ToString());
	}
}

void UUWCalendarSubsystem::AdvanceDays(int32 Days)
{
	for (int32 i = 0; i < Days; ++i)
	{
		AdvanceOneDay();
	}
}

// ========== Private Implementation ==========

void UUWCalendarSubsystem::FindDayNightCycle()
{
	bDayNightCycleSearched = true;

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Search for the first AUWDayNightCycle actor in the world
	for (TActorIterator<AUWDayNightCycle> It(World); It; ++It)
	{
		CachedDayNightCycle = *It;
		PreviousTimeOfDay = CachedDayNightCycle->GetTimeOfDay();

		UE_LOG(LogUWEnvironment, Log, TEXT("CalendarSubsystem: Found DayNightCycle actor '%s'"),
			*CachedDayNightCycle->GetName());
		return;
	}

	UE_LOG(LogUWEnvironment, Verbose, TEXT("CalendarSubsystem: No DayNightCycle actor found in world"));
}

void UUWCalendarSubsystem::AdvanceOneDay()
{
	const FUWCalendarDate OldDate = CurrentDate;
	const EUWSeason OldSeason = CurrentSeason;
	const int32 OldMonth = CurrentDate.Month;
	const int32 OldYear = CurrentDate.Year;

	// Advance day
	CurrentDate.Day++;
	CurrentDate.DayOfWeek = (CurrentDate.DayOfWeek + 1) % DaysPerWeek;
	TotalDaysElapsed++;

	bool bMonthChanged = false;
	bool bYearChanged = false;

	// Check month rollover
	if (CurrentDate.Day > DaysPerMonth)
	{
		CurrentDate.Day = 1;
		CurrentDate.Month++;
		bMonthChanged = true;

		// Check year rollover
		if (CurrentDate.Month > MonthsPerYear)
		{
			CurrentDate.Month = 1;
			CurrentDate.Year++;
			bYearChanged = true;
		}
	}

	// Recalculate season
	CurrentSeason = CalculateSeasonForMonth(CurrentDate.Month);

	// Broadcast date change
	OnDateChanged.Broadcast(OldDate, CurrentDate);

	UE_LOG(LogUWEnvironment, Verbose, TEXT("CalendarSubsystem: New day — %s (total days: %d)"),
		*GetFormattedDate(), TotalDaysElapsed);

	// Broadcast month change
	if (bMonthChanged)
	{
		OnNewMonth.Broadcast(CurrentDate.Month, CurrentDate.Year);

		UE_LOG(LogUWEnvironment, Log, TEXT("CalendarSubsystem: New month — %s, Year %d"),
			*GetMonthName().ToString(), CurrentDate.Year);
	}

	// Broadcast year change
	if (bYearChanged)
	{
		OnNewYear.Broadcast(CurrentDate.Year);

		UE_LOG(LogUWEnvironment, Log, TEXT("CalendarSubsystem: New year — Year %d"), CurrentDate.Year);
	}

	// Broadcast season change
	if (OldSeason != CurrentSeason)
	{
		OnSeasonChanged.Broadcast(OldSeason, CurrentSeason);

		UE_LOG(LogUWEnvironment, Log, TEXT("CalendarSubsystem: Season changed from %s to %s"),
			*UEnum::GetValueAsString(OldSeason),
			*UEnum::GetValueAsString(CurrentSeason));
	}
}

EUWSeason UUWCalendarSubsystem::CalculateSeasonForMonth(int32 Month) const
{
	// If explicit MonthToSeason mapping is provided, use it
	const int32 ArrayIndex = Month - 1;
	if (MonthToSeason.IsValidIndex(ArrayIndex))
	{
		return MonthToSeason[ArrayIndex];
	}

	// Default: divide months into 4 equal quarters
	// Month 1-based: Spring = first quarter, Summer = second, Autumn = third, Winter = fourth
	if (MonthsPerYear < 4)
	{
		// With fewer than 4 months, cycle through seasons directly
		const int32 SeasonIndex = ArrayIndex % 4;
		return static_cast<EUWSeason>(SeasonIndex);
	}

	const float FractionOfYear = static_cast<float>(ArrayIndex) / static_cast<float>(MonthsPerYear);

	if (FractionOfYear < 0.25f)
	{
		return EUWSeason::Spring;
	}
	if (FractionOfYear < 0.5f)
	{
		return EUWSeason::Summer;
	}
	if (FractionOfYear < 0.75f)
	{
		return EUWSeason::Autumn;
	}
	return EUWSeason::Winter;
}

void UUWCalendarSubsystem::UpdateTimeFromDayNightCycle()
{
	if (!CachedDayNightCycle)
	{
		return;
	}

	// Convert 0-1 time-of-day to hours and minutes
	// 0.0 = midnight (00:00), 0.25 = 06:00, 0.5 = 12:00, 0.75 = 18:00
	const float TimeOfDay = CachedDayNightCycle->GetTimeOfDay();
	const float TotalHours = TimeOfDay * 24.0f;

	CurrentTime.Hour = FMath::Clamp(FMath::FloorToInt32(TotalHours), 0, 23);
	CurrentTime.Minute = FMath::Clamp(FMath::FloorToInt32(FMath::Fmod(TotalHours, 1.0f) * 60.0f), 0, 59);
}

void UUWCalendarSubsystem::InitializeDefaultNames()
{
	// Initialize day names if empty
	if (DayNames.Num() == 0)
	{
		DayNames.Reserve(DaysPerWeek);
		for (int32 i = 0; i < DaysPerWeek; ++i)
		{
			DayNames.Add(FText::FromString(FString::Printf(TEXT("Day %d"), i + 1)));
		}
	}

	// Initialize month names if empty
	if (MonthNames.Num() == 0)
	{
		MonthNames.Reserve(MonthsPerYear);
		for (int32 i = 0; i < MonthsPerYear; ++i)
		{
			MonthNames.Add(FText::FromString(FString::Printf(TEXT("Month %d"), i + 1)));
		}
	}
}

void UUWCalendarSubsystem::ValidateDate(FUWCalendarDate& Date) const
{
	Date.Year = FMath::Max(Date.Year, 1);
	Date.Month = FMath::Clamp(Date.Month, 1, MonthsPerYear);
	Date.Day = FMath::Clamp(Date.Day, 1, DaysPerMonth);
	Date.DayOfWeek = FMath::Clamp(Date.DayOfWeek, 0, DaysPerWeek - 1);
}
