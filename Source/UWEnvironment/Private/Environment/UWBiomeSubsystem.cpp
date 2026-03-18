// Copyright NALWorlds Team. All Rights Reserved.

#include "Environment/UWBiomeSubsystem.h"
#include "Environment/UWBiomeVolume.h"
#include "Environment/UWBiomeData.h"
#include "Environment/UWCalendarSubsystem.h"
#include "Environment/UWDayNightCycle.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UWEnvironment.h"

DEFINE_LOG_CATEGORY(LogUWBiome);

// ========== UWorldSubsystem ==========

void UUWBiomeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	UE_LOG(LogUWBiome, Log, TEXT("BiomeSubsystem: Initialized"));
}

void UUWBiomeSubsystem::Deinitialize()
{
	// Clear the timer
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UpdateTimerHandle);
	}

	RegisteredBiomes.Empty();
	PlayerBiomeMap.Empty();

	UE_LOG(LogUWBiome, Log, TEXT("BiomeSubsystem: Deinitialized"));

	Super::Deinitialize();
}

// ========== Registration ==========

void UUWBiomeSubsystem::RegisterBiome(AUWBiomeVolume* InVolume)
{
	if (!InVolume)
	{
		return;
	}

	// Avoid duplicates
	for (const TWeakObjectPtr<AUWBiomeVolume>& Existing : RegisteredBiomes)
	{
		if (Existing.Get() == InVolume)
		{
			return;
		}
	}

	RegisteredBiomes.Add(InVolume);

	// Sort by priority (highest first) so queries can early-out
	RegisteredBiomes.Sort([](const TWeakObjectPtr<AUWBiomeVolume>& A, const TWeakObjectPtr<AUWBiomeVolume>& B)
	{
		const AUWBiomeVolume* VolumeA = A.Get();
		const AUWBiomeVolume* VolumeB = B.Get();
		if (!VolumeA) return false;
		if (!VolumeB) return true;
		return VolumeA->Priority > VolumeB->Priority;
	});

	UE_LOG(LogUWBiome, Verbose, TEXT("BiomeSubsystem: Registered biome volume '%s' (total: %d)"),
		*InVolume->GetName(), RegisteredBiomes.Num());

	// Start the update timer if this is the first biome and a world is available
	if (RegisteredBiomes.Num() == 1)
	{
		if (UWorld* World = GetWorld())
		{
			if (!UpdateTimerHandle.IsValid())
			{
				World->GetTimerManager().SetTimer(
					UpdateTimerHandle,
					this,
					&UUWBiomeSubsystem::UpdatePlayerBiomes,
					UpdateInterval,
					true, // looping
					UpdateInterval // first delay
				);

				UE_LOG(LogUWBiome, Verbose, TEXT("BiomeSubsystem: Started update timer (interval=%.2fs)"), UpdateInterval);
			}
		}
	}
}

void UUWBiomeSubsystem::UnregisterBiome(AUWBiomeVolume* InVolume)
{
	if (!InVolume)
	{
		return;
	}

	RegisteredBiomes.RemoveAll([InVolume](const TWeakObjectPtr<AUWBiomeVolume>& Entry)
	{
		return !Entry.IsValid() || Entry.Get() == InVolume;
	});

	UE_LOG(LogUWBiome, Verbose, TEXT("BiomeSubsystem: Unregistered biome volume '%s' (remaining: %d)"),
		*InVolume->GetName(), RegisteredBiomes.Num());

	// Stop the timer if no biomes remain
	if (RegisteredBiomes.Num() == 0)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(UpdateTimerHandle);

			UE_LOG(LogUWBiome, Verbose, TEXT("BiomeSubsystem: Stopped update timer (no biomes registered)"));
		}
	}
}

// ========== Queries ==========

UUWBiomeData* UUWBiomeSubsystem::GetBiomeAtLocation(const FVector& InLocation) const
{
	// RegisteredBiomes is sorted by priority (highest first).
	// Return the first volume that contains the location.
	for (const TWeakObjectPtr<AUWBiomeVolume>& WeakVolume : RegisteredBiomes)
	{
		AUWBiomeVolume* Volume = WeakVolume.Get();
		if (!Volume || Volume->bIsDefaultBiome)
		{
			continue;
		}

		if (Volume->ContainsLocation(InLocation) && Volume->BiomeData)
		{
			return Volume->BiomeData;
		}
	}

	// Fall back to default biome
	if (AUWBiomeVolume* DefaultVolume = GetDefaultBiomeVolume())
	{
		return DefaultVolume->BiomeData;
	}

	return nullptr;
}

FGameplayTag UUWBiomeSubsystem::GetBiomeTagAtLocation(const FVector& InLocation) const
{
	if (UUWBiomeData* Data = GetBiomeAtLocation(InLocation))
	{
		return Data->BiomeTag;
	}
	return FGameplayTag();
}

TArray<UUWBiomeData*> UUWBiomeSubsystem::GetBlendedBiomesAtLocation(const FVector& InLocation, TArray<float>& OutWeights) const
{
	TArray<UUWBiomeData*> Results;
	OutWeights.Empty();

	for (const TWeakObjectPtr<AUWBiomeVolume>& WeakVolume : RegisteredBiomes)
	{
		AUWBiomeVolume* Volume = WeakVolume.Get();
		if (!Volume || !Volume->BiomeData || Volume->bIsDefaultBiome)
		{
			continue;
		}

		const float Weight = Volume->GetBlendWeight(InLocation);
		if (Weight > 0.0f)
		{
			Results.Add(Volume->BiomeData);
			OutWeights.Add(Weight);
		}
	}

	// If nothing overlaps, include the default biome with weight 1.0
	if (Results.Num() == 0)
	{
		if (AUWBiomeVolume* DefaultVolume = GetDefaultBiomeVolume())
		{
			if (DefaultVolume->BiomeData)
			{
				Results.Add(DefaultVolume->BiomeData);
				OutWeights.Add(1.0f);
			}
		}
	}

	// Normalize weights so they sum to 1.0 (for blending purposes)
	float TotalWeight = 0.0f;
	for (float W : OutWeights)
	{
		TotalWeight += W;
	}

	if (TotalWeight > 0.0f && !FMath::IsNearlyEqual(TotalWeight, 1.0f, KINDA_SMALL_NUMBER))
	{
		const float InvTotal = 1.0f / TotalWeight;
		for (float& W : OutWeights)
		{
			W *= InvTotal;
		}
	}

	return Results;
}

float UUWBiomeSubsystem::GetTemperatureAtLocation(const FVector& InLocation) const
{
	UUWBiomeData* Data = GetBiomeAtLocation(InLocation);
	if (!Data)
	{
		// No biome data — return a generic comfortable temperature
		return 20.0f;
	}

	const float BaseTemp = Data->TemperatureBase;
	const float SeasonMod = GetSeasonalTemperatureModifier(Data->TemperatureVariance);
	const float TimeMod = GetTimeOfDayTemperatureModifier();

	return BaseTemp + SeasonMod + TimeMod;
}

FGameplayTag UUWBiomeSubsystem::SelectWeatherForBiome(const UUWBiomeData* InBiomeData) const
{
	if (!InBiomeData || InBiomeData->WeatherProbabilities.Num() == 0)
	{
		return FGameplayTag();
	}

	// Sum all weights
	float TotalWeight = 0.0f;
	for (const FUWWeatherWeight& Entry : InBiomeData->WeatherProbabilities)
	{
		TotalWeight += FMath::Max(Entry.Weight, 0.0f);
	}

	if (TotalWeight <= 0.0f)
	{
		return FGameplayTag();
	}

	// Roll a random value in [0, TotalWeight)
	const float Roll = FMath::FRand() * TotalWeight;
	float Accumulator = 0.0f;

	for (const FUWWeatherWeight& Entry : InBiomeData->WeatherProbabilities)
	{
		Accumulator += FMath::Max(Entry.Weight, 0.0f);
		if (Roll < Accumulator)
		{
			return Entry.WeatherTag;
		}
	}

	// Floating-point edge case — return the last entry
	return InBiomeData->WeatherProbabilities.Last().WeatherTag;
}

TArray<AUWBiomeVolume*> UUWBiomeSubsystem::GetRegisteredBiomes() const
{
	TArray<AUWBiomeVolume*> Result;
	Result.Reserve(RegisteredBiomes.Num());

	for (const TWeakObjectPtr<AUWBiomeVolume>& WeakVolume : RegisteredBiomes)
	{
		if (AUWBiomeVolume* Volume = WeakVolume.Get())
		{
			Result.Add(Volume);
		}
	}

	return Result;
}

// ========== Player Tracking ==========

void UUWBiomeSubsystem::UpdatePlayerBiomes()
{
	PurgeStaleEntries();
	EnsureCaches();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Iterate all player controllers
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}

		APawn* PlayerPawn = PC->GetPawn();
		if (!PlayerPawn)
		{
			continue;
		}

		const FVector PawnLocation = PlayerPawn->GetActorLocation();
		UUWBiomeData* CurrentBiomeData = GetBiomeAtLocation(PawnLocation);

		// Look up previous biome for this player
		UUWBiomeData* PreviousBiome = nullptr;
		if (TWeakObjectPtr<UUWBiomeData>* Found = PlayerBiomeMap.Find(PC))
		{
			PreviousBiome = Found->Get();
		}

		if (CurrentBiomeData != PreviousBiome)
		{
			// Biome changed
			PlayerBiomeMap.FindOrAdd(PC) = CurrentBiomeData;

			OnPlayerBiomeChanged.Broadcast(PC, PreviousBiome, CurrentBiomeData);

			UE_LOG(LogUWBiome, Log, TEXT("BiomeSubsystem: Player '%s' biome changed from '%s' to '%s'"),
				*PC->GetName(),
				PreviousBiome ? *PreviousBiome->BiomeName.ToString() : TEXT("(none)"),
				CurrentBiomeData ? *CurrentBiomeData->BiomeName.ToString() : TEXT("(none)"));

			// Apply gameplay modifiers to the character
			if (ACharacter* Character = Cast<ACharacter>(PlayerPawn))
			{
				if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
				{
					// Restore previous modifier before applying new one
					if (PreviousBiome && !FMath::IsNearlyEqual(PreviousBiome->MovementSpeedModifier, 1.0f))
					{
						// Undo old modifier: divide by old, multiply by new
						const float OldModifier = FMath::Max(PreviousBiome->MovementSpeedModifier, 0.01f);
						MoveComp->MaxWalkSpeed /= OldModifier;
					}

					if (CurrentBiomeData && !FMath::IsNearlyEqual(CurrentBiomeData->MovementSpeedModifier, 1.0f))
					{
						MoveComp->MaxWalkSpeed *= CurrentBiomeData->MovementSpeedModifier;
					}
				}
			}
		}
	}

	// Clean up entries for disconnected players
	TArray<TWeakObjectPtr<APlayerController>> StalePCs;
	for (auto& Pair : PlayerBiomeMap)
	{
		if (!Pair.Key.IsValid())
		{
			StalePCs.Add(Pair.Key);
		}
	}
	for (const auto& StalePC : StalePCs)
	{
		PlayerBiomeMap.Remove(StalePC);
	}
}

// ========== Private Helpers ==========

void UUWBiomeSubsystem::EnsureCaches()
{
	if (bCachesInitialized)
	{
		// Re-check if references went stale
		if (!CachedCalendarSubsystem.IsValid())
		{
			if (UWorld* World = GetWorld())
			{
				CachedCalendarSubsystem = World->GetSubsystem<UUWCalendarSubsystem>();
			}
		}

		if (!CachedDayNightCycle.IsValid())
		{
			if (UWorld* World = GetWorld())
			{
				for (TActorIterator<AUWDayNightCycle> It(World); It; ++It)
				{
					CachedDayNightCycle = *It;
					break;
				}
			}
		}
		return;
	}

	bCachesInitialized = true;

	if (UWorld* World = GetWorld())
	{
		CachedCalendarSubsystem = World->GetSubsystem<UUWCalendarSubsystem>();

		for (TActorIterator<AUWDayNightCycle> It(World); It; ++It)
		{
			CachedDayNightCycle = *It;
			break;
		}
	}

	if (CachedCalendarSubsystem.IsValid())
	{
		UE_LOG(LogUWBiome, Verbose, TEXT("BiomeSubsystem: Found CalendarSubsystem"));
	}
	if (CachedDayNightCycle.IsValid())
	{
		UE_LOG(LogUWBiome, Verbose, TEXT("BiomeSubsystem: Found DayNightCycle actor '%s'"),
			*CachedDayNightCycle->GetName());
	}
}

AUWBiomeVolume* UUWBiomeSubsystem::GetDefaultBiomeVolume() const
{
	for (const TWeakObjectPtr<AUWBiomeVolume>& WeakVolume : RegisteredBiomes)
	{
		AUWBiomeVolume* Volume = WeakVolume.Get();
		if (Volume && Volume->bIsDefaultBiome && Volume->BiomeData)
		{
			return Volume;
		}
	}
	return nullptr;
}

float UUWBiomeSubsystem::GetSeasonalTemperatureModifier(float InVariance) const
{
	if (!CachedCalendarSubsystem.IsValid())
	{
		return 0.0f;
	}

	const UUWCalendarSubsystem* Calendar = CachedCalendarSubsystem.Get();

	// Map season to a modifier fraction of the variance.
	// Summer is hottest (+variance), Winter is coldest (-variance),
	// Spring and Autumn are neutral (0).
	switch (Calendar->GetSeason())
	{
	case EUWSeason::Spring:
		return 0.0f;

	case EUWSeason::Summer:
		return InVariance;

	case EUWSeason::Autumn:
		return 0.0f;

	case EUWSeason::Winter:
		return -InVariance;

	default:
		return 0.0f;
	}
}

float UUWBiomeSubsystem::GetTimeOfDayTemperatureModifier() const
{
	if (!CachedDayNightCycle.IsValid())
	{
		return 0.0f;
	}

	const AUWDayNightCycle* DayNight = CachedDayNightCycle.Get();
	const float TimeOfDay = DayNight->GetTimeOfDay();

	// Model temperature as a sine curve peaking at solar noon (0.5 in time-of-day).
	// 0.0 (midnight) = coldest (-5 C), 0.5 (noon) = warmest (+5 C).
	// Using a cosine shifted so that midnight (0.0) gives cos(0) = 1.0 mapped to -5,
	// and noon (0.5) gives cos(PI) = -1.0 mapped to +5.
	//
	// Modifier = -5.0 * cos(2 * PI * TimeOfDay)
	// At TimeOfDay 0.0: -5.0 * cos(0)   = -5.0 (coldest at midnight)
	// At TimeOfDay 0.5: -5.0 * cos(PI)  = +5.0 (warmest at noon)
	// At TimeOfDay 0.25: -5.0 * cos(PI/2) = 0.0 (neutral at dawn)
	// At TimeOfDay 0.75: -5.0 * cos(3PI/2) = 0.0 (neutral at dusk)

	static constexpr float MaxTimeDelta = 5.0f;
	return -MaxTimeDelta * FMath::Cos(2.0f * PI * TimeOfDay);
}

void UUWBiomeSubsystem::PurgeStaleEntries()
{
	RegisteredBiomes.RemoveAll([](const TWeakObjectPtr<AUWBiomeVolume>& Entry)
	{
		return !Entry.IsValid();
	});
}
