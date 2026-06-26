// Copyright NALWorlds Team. All Rights Reserved.

#include "History/UWHistorySubsystem.h"
#include "Core/UWSimulationTags.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameplayTagsManager.h"
#include "HAL/FileManager.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWHistory, Log, All);

namespace UWHistory_Internal
{
	/** Tag-cache helper: resolve a tag once, log a single warning on miss. */
	static FGameplayTag RequestTagSafe(const TCHAR* TagName)
	{
		const FGameplayTag Tag = UGameplayTagsManager::Get().RequestGameplayTag(FName(TagName), /*ErrorIfNotFound=*/false);
		if (!Tag.IsValid())
		{
			UE_LOG(LogUWHistory, Verbose, TEXT("UWHistory: tag '%s' not found (will be skipped)."), TagName);
		}
		return Tag;
	}
}

// =============================================================================
// USubsystem
// =============================================================================
void UUWHistorySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Events.Reset();
	SimReputation.Reset();
	SimPopulation.Reset();
	LastSeed = 0;
	LastYears = 0;

	if (bAutoGenerate)
	{
		UE_LOG(LogUWHistory, Log, TEXT("UWHistory: auto-generating %d years with seed %d"),
			DefaultYears, DefaultSeed);
		GenerateHistory(DefaultYears, DefaultSeed);
	}
}

void UUWHistorySubsystem::Deinitialize()
{
	Events.Reset();
	SimReputation.Reset();
	SimPopulation.Reset();
	Super::Deinitialize();
}

UUWHistorySubsystem* UUWHistorySubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	return World ? World->GetSubsystem<UUWHistorySubsystem>() : nullptr;
}

// =============================================================================
// Generation
// =============================================================================
int32 UUWHistorySubsystem::GenerateHistory(int32 Years, int32 Seed)
{
	Events.Reset();
	SimReputation.Reset();
	SimPopulation.Reset();

	LastSeed = Seed;
	LastYears = FMath::Max(0, Years);

	FRandomStream Rand(Seed);

	// Seed default factions if none configured. We resolve by name so the
	// subsystem stays decoupled from the UEWorldsCore link-time symbols; users
	// can override SimulatedFactions in BP without needing to know about
	// UWTags::Faction_*.
	if (SimulatedFactions.Num() == 0)
	{
		const TCHAR* DefaultTagNames[] = {
			TEXT("UW.Faction.Civilian"),
			TEXT("UW.Faction.Bandit"),
			TEXT("UW.Faction.Guard"),
			TEXT("UW.Faction.Wildlife"),
			TEXT("UW.Faction.Merchant"),
		};
		for (const TCHAR* Name : DefaultTagNames)
		{
			const FGameplayTag T = UWHistory_Internal::RequestTagSafe(Name);
			if (T.IsValid())
			{
				SimulatedFactions.Add(T);
			}
		}
	}

	// Strip any invalid entries (deferred-construction safety).
	SimulatedFactions.RemoveAll([](const FGameplayTag& T) { return !T.IsValid(); });

	if (SimulatedFactions.Num() < 2)
	{
		UE_LOG(LogUWHistory, Warning, TEXT("UWHistory: <2 valid factions; no inter-faction events will spawn."));
	}

	// Init reputations and populations.
	for (const FGameplayTag& F : SimulatedFactions)
	{
		SimPopulation.Add(F, Rand.FRandRange(100.0f, 500.0f));
		for (const FGameplayTag& G : SimulatedFactions)
		{
			if (F != G)
			{
				SimReputation.Add({F, G}, Rand.RandRange(-200, 200));
			}
		}
	}

	for (int32 Y = 0; Y < LastYears; ++Y)
	{
		for (int32 M = 0; M < 12; ++M)
		{
			TickMonth(Y, M, Rand);
		}
	}

	UE_LOG(LogUWHistory, Log, TEXT("UWHistory: generated %d events over %d years (seed=%d)"),
		Events.Num(), LastYears, Seed);

	return Events.Num();
}

void UUWHistorySubsystem::TickMonth(int32 Year, int32 Month, FRandomStream& Rand)
{
	// Faction tension drift — random walk.
	for (auto& Pair : SimReputation)
	{
		Pair.Value = FMath::Clamp(Pair.Value + Rand.RandRange(-3, 3), -1000, 1000);
	}

	// Population growth (logistic, capped).
	for (auto& Pop : SimPopulation)
	{
		constexpr float K = 1000.0f;
		constexpr float Rate = 0.005f;
		Pop.Value += Rate * Pop.Value * (1.0f - Pop.Value / K);
		if (Pop.Value < 1.0f) { Pop.Value = 1.0f; }
	}

	// Per-month event chances (rolled independently).
	if (Rand.FRand() < 0.02f) { TrySpawnWar(Year, Month, Rand); }      // ~2% / month
	if (Rand.FRand() < 0.01f) { TrySpawnPlague(Year, Month, Rand); }   // ~1% / month
	if (Rand.FRand() < 0.05f) { TrySpawnHero(Year, Month, Rand); }     // ~5% / month
}

// =============================================================================
// Event spawners
// =============================================================================
void UUWHistorySubsystem::TrySpawnWar(int32 Year, int32 Month, FRandomStream& Rand)
{
	if (SimulatedFactions.Num() < 2)
	{
		return;
	}

	// Find the pair with the lowest reputation; require rep < -400.
	const TPair<FGameplayTag, FGameplayTag>* WorstKey = nullptr;
	int32 WorstRep = TNumericLimits<int32>::Max();
	for (const auto& Pair : SimReputation)
	{
		if (Pair.Value < WorstRep)
		{
			WorstRep = Pair.Value;
			WorstKey = &Pair.Key;
		}
	}

	if (!WorstKey || WorstRep >= -400)
	{
		return;
	}

	FUWHistoricalEvent Evt;
	Evt.Year = Year;
	Evt.Month = Month;
	Evt.EventTag = UWTags::Event_History_War;
	Evt.PrimaryFaction = WorstKey->Key;
	Evt.SecondaryFaction = WorstKey->Value;
	Evt.Severity = (WorstRep <= -800) ? 2 : (WorstRep <= -600 ? 1 : 0);
	Evt.Name = GenerateEventName(Evt.EventTag, Evt.PrimaryFaction, Rand);

	Events.Add(Evt);
	ApplyEventEffects(Evt);
}

void UUWHistorySubsystem::TrySpawnPlague(int32 Year, int32 Month, FRandomStream& Rand)
{
	if (SimulatedFactions.Num() == 0)
	{
		return;
	}

	const FGameplayTag Target = SimulatedFactions[Rand.RandRange(0, SimulatedFactions.Num() - 1)];

	// Naive resistance: Wildlife / Guard get a 50% skip chance.
	const FString FactionStr = Target.ToString();
	const bool bResistant = FactionStr.Contains(TEXT("Wildlife")) || FactionStr.Contains(TEXT("Guard"));
	if (bResistant && Rand.FRand() < 0.5f)
	{
		return;
	}

	FUWHistoricalEvent Evt;
	Evt.Year = Year;
	Evt.Month = Month;
	Evt.EventTag = UWTags::Event_History_Plague;
	Evt.PrimaryFaction = Target;
	Evt.Severity = (Rand.FRand() < 0.2f) ? 2 : (Rand.FRand() < 0.5f ? 1 : 0);
	Evt.Name = GenerateEventName(Evt.EventTag, Target, Rand);

	Events.Add(Evt);
	ApplyEventEffects(Evt);
}

void UUWHistorySubsystem::TrySpawnHero(int32 Year, int32 Month, FRandomStream& Rand)
{
	if (SimulatedFactions.Num() == 0)
	{
		return;
	}

	const FGameplayTag Faction = SimulatedFactions[Rand.RandRange(0, SimulatedFactions.Num() - 1)];

	FUWHistoricalEvent Evt;
	Evt.Year = Year;
	Evt.Month = Month;
	Evt.EventTag = UWTags::Event_History_Hero;
	Evt.PrimaryFaction = Faction;
	Evt.Severity = 0;
	Evt.Name = GenerateEventName(Evt.EventTag, Faction, Rand);
	Evt.NamedActors.Add(Evt.Name);

	Events.Add(Evt);
	ApplyEventEffects(Evt);
}

// =============================================================================
// Naming
// =============================================================================
FString UUWHistorySubsystem::GenerateEventName(FGameplayTag EventType, FGameplayTag PrimaryFaction, FRandomStream& Rand) const
{
	static const TArray<FString> Colors = {
		TEXT("Crimson"), TEXT("Iron"), TEXT("Sable"), TEXT("Golden"),
		TEXT("Silent"),  TEXT("Wretched"), TEXT("Frostbound"), TEXT("Sunless"),
		TEXT("Hollow"),  TEXT("Bleeding")
	};
	static const TArray<FString> Subjects = {
		TEXT("Throne"), TEXT("Crown"), TEXT("Banner"), TEXT("Tide"),
		TEXT("Ashes"),  TEXT("Reckoning"), TEXT("Sorrow")
	};

	const FString Color = Colors[Rand.RandRange(0, Colors.Num() - 1)];

	const FString TagStr = EventType.ToString();
	if (TagStr.Contains(TEXT("War")))
	{
		const FString Subj = Subjects[Rand.RandRange(0, Subjects.Num() - 1)];
		return FString::Printf(TEXT("War of the %s %s"), *Color, *Subj);
	}
	if (TagStr.Contains(TEXT("Plague")))
	{
		return FString::Printf(TEXT("The %s Plague"), *Color);
	}
	if (TagStr.Contains(TEXT("Hero")))
	{
		static const TArray<FString> Names = {
			TEXT("Mara"), TEXT("Kael"), TEXT("Lyra"), TEXT("Brann"),
			TEXT("Eda"),  TEXT("Garth"), TEXT("Vesna")
		};
		static const TArray<FString> Titles = {
			TEXT("the Brave"), TEXT("the Wise"), TEXT("Stormborn"),
			TEXT("the Resolute"), TEXT("the Kind")
		};
		return FString::Printf(TEXT("%s %s"),
			*Names [Rand.RandRange(0, Names.Num()  - 1)],
			*Titles[Rand.RandRange(0, Titles.Num() - 1)]);
	}
	if (TagStr.Contains(TEXT("Famine")))
	{
		return FString::Printf(TEXT("The %s Famine"), *Color);
	}
	if (TagStr.Contains(TEXT("Migration")))
	{
		return FString::Printf(TEXT("The %s Migration"), *Color);
	}
	return FString::Printf(TEXT("The %s Year"), *Color);
}

// =============================================================================
// Side-effects on the in-sim faction state
// =============================================================================
void UUWHistorySubsystem::ApplyEventEffects(const FUWHistoricalEvent& Evt)
{
	const FString TagStr = Evt.EventTag.ToString();

	if (TagStr.Contains(TEXT("War")) && Evt.PrimaryFaction.IsValid() && Evt.SecondaryFaction.IsValid())
	{
		// Drive rep further negative (-200, bidirectional, clamped).
		if (int32* RepAB = SimReputation.Find({Evt.PrimaryFaction, Evt.SecondaryFaction}))
		{
			*RepAB = FMath::Clamp(*RepAB - 200, -1000, 1000);
		}
		if (int32* RepBA = SimReputation.Find({Evt.SecondaryFaction, Evt.PrimaryFaction}))
		{
			*RepBA = FMath::Clamp(*RepBA - 200, -1000, 1000);
		}

		// -10% population on both sides (war casualties).
		if (float* PopA = SimPopulation.Find(Evt.PrimaryFaction))
		{
			*PopA = FMath::Max(1.0f, *PopA * 0.9f);
		}
		if (float* PopB = SimPopulation.Find(Evt.SecondaryFaction))
		{
			*PopB = FMath::Max(1.0f, *PopB * 0.9f);
		}
	}
	else if (TagStr.Contains(TEXT("Plague")) && Evt.PrimaryFaction.IsValid())
	{
		if (float* Pop = SimPopulation.Find(Evt.PrimaryFaction))
		{
			*Pop = FMath::Max(1.0f, *Pop * 0.7f); // -30% population
		}
	}
	else if (TagStr.Contains(TEXT("Hero")) && Evt.PrimaryFaction.IsValid())
	{
		// Heroes boost relations with all other factions by +30 (rep cap aware).
		for (const FGameplayTag& Other : SimulatedFactions)
		{
			if (Other == Evt.PrimaryFaction) { continue; }
			if (int32* RepAB = SimReputation.Find({Evt.PrimaryFaction, Other}))
			{
				*RepAB = FMath::Clamp(*RepAB + 30, -1000, 1000);
			}
		}
	}
}

// =============================================================================
// Query API
// =============================================================================
void UUWHistorySubsystem::QueryEvents(FGameplayTagContainer Tags, TArray<FUWHistoricalEvent>& OutEvents) const
{
	OutEvents.Reset();
	if (Tags.IsEmpty())
	{
		return;
	}
	for (const FUWHistoricalEvent& Evt : Events)
	{
		if (Evt.EventTag.MatchesAny(Tags))
		{
			OutEvents.Add(Evt);
		}
	}
}

void UUWHistorySubsystem::GetFactionEvents(FGameplayTag FactionTag, TArray<FUWHistoricalEvent>& OutEvents) const
{
	OutEvents.Reset();
	if (!FactionTag.IsValid())
	{
		return;
	}
	for (const FUWHistoricalEvent& Evt : Events)
	{
		if (Evt.PrimaryFaction == FactionTag || Evt.SecondaryFaction == FactionTag)
		{
			OutEvents.Add(Evt);
		}
	}
}

// =============================================================================
// Persistence
// =============================================================================
FString UUWHistorySubsystem::ResolveHistoryPath(const FString& FilePath) const
{
	if (FPaths::IsRelative(FilePath))
	{
		return FPaths::ProjectSavedDir() / TEXT("History") / FilePath;
	}
	return FilePath;
}

bool UUWHistorySubsystem::SaveToJson(const FString& FilePath) const
{
	FUWHistorySaveData SaveData;
	SaveData.FormatVersion = 1;
	SaveData.Seed = LastSeed;
	SaveData.Years = LastYears;
	SaveData.Events = Events;

	FString JsonString;
	if (!FJsonObjectConverter::UStructToJsonObjectString(SaveData, JsonString,
		/*CheckFlags=*/0, /*SkipFlags=*/0, /*Indent=*/0, /*ExportCb=*/nullptr,
		/*bPrettyPrint=*/true))
	{
		UE_LOG(LogUWHistory, Warning, TEXT("UWHistory: failed to serialise history to JSON."));
		return false;
	}

	const FString FullPath = ResolveHistoryPath(FilePath);
	const FString DirPath = FPaths::GetPath(FullPath);
	if (!DirPath.IsEmpty())
	{
		IFileManager::Get().MakeDirectory(*DirPath, /*Tree=*/true);
	}

	if (!FFileHelper::SaveStringToFile(JsonString, *FullPath))
	{
		UE_LOG(LogUWHistory, Warning, TEXT("UWHistory: failed to write history JSON to '%s'."), *FullPath);
		return false;
	}

	UE_LOG(LogUWHistory, Log, TEXT("UWHistory: wrote %d events to '%s'."), Events.Num(), *FullPath);
	return true;
}

bool UUWHistorySubsystem::LoadFromJson(const FString& FilePath)
{
	const FString FullPath = ResolveHistoryPath(FilePath);

	FString JsonString;
	if (!FFileHelper::LoadFileToString(JsonString, *FullPath))
	{
		UE_LOG(LogUWHistory, Warning, TEXT("UWHistory: could not read history JSON from '%s'."), *FullPath);
		return false;
	}

	FUWHistorySaveData Loaded;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(JsonString, &Loaded, 0, 0))
	{
		UE_LOG(LogUWHistory, Warning, TEXT("UWHistory: failed to parse history JSON at '%s'."), *FullPath);
		return false;
	}

	Events    = MoveTemp(Loaded.Events);
	LastSeed  = Loaded.Seed;
	LastYears = Loaded.Years;

	UE_LOG(LogUWHistory, Log, TEXT("UWHistory: loaded %d events from '%s' (seed=%d, years=%d)."),
		Events.Num(), *FullPath, LastSeed, LastYears);
	return true;
}
