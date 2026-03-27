// Copyright NALWorlds Team. All Rights Reserved.

#include "RunManager/UWRunManagerSubsystem.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "UWGameplay.h"

// ============================================================================
// Lifecycle
// ============================================================================

void UUWRunManagerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	CurrentState = EUWRunState::None;
	CurrentRoom = 0;
	bMetaLoaded = false;

	UE_LOG(LogUWGameplay, Log, TEXT("UWRunManagerSubsystem initialized."));
}

void UUWRunManagerSubsystem::Deinitialize()
{
	// If a run is still active, save meta-progression before shutdown
	if (IsRunActive() && bMetaLoaded)
	{
		UpdateRunDuration();
		SaveMetaProgression();
	}

	CurrentState = EUWRunState::None;
	CurrentRoom = 0;
	CurrentPerkOptions.Empty();

	UE_LOG(LogUWGameplay, Log, TEXT("UWRunManagerSubsystem deinitialized."));
	Super::Deinitialize();
}

// ============================================================================
// Run Control
// ============================================================================

bool UUWRunManagerSubsystem::StartRun(const FUWRunConfig& Config)
{
	if (IsRunActive())
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWRunManagerSubsystem::StartRun — a run is already active (state=%d)."),
			static_cast<int32>(CurrentState));
		return false;
	}

	if (Config.TotalRooms <= 0)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWRunManagerSubsystem::StartRun — TotalRooms must be > 0."));
		return false;
	}

	// Store config
	ActiveConfig = Config;
	ActiveSaveSlot = Config.MetaProgressionSaveSlot;

	// Load meta-progression if not already loaded
	if (!bMetaLoaded)
	{
		LoadMetaProgression();
	}

	// Initialize seeded RNG
	if (Config.Seed == 0)
	{
		// Generate a truly random seed
		const int32 GeneratedSeed = FMath::Rand();
		RunRandom.Initialize(GeneratedSeed);
		CurrentStats.RunSeed = GeneratedSeed;
	}
	else
	{
		RunRandom.Initialize(Config.Seed);
		CurrentStats.RunSeed = Config.Seed;
	}

	// Reset run stats
	CurrentStats.RoomsCleared = 0;
	CurrentStats.EnemiesKilled = 0;
	CurrentStats.DamageTaken = 0.f;
	CurrentStats.DamageDealt = 0.f;
	CurrentStats.RunDuration = 0.f;
	CurrentStats.ChosenPerks.Empty();
	CurrentStats.bSuccessful = false;
	CurrentStats.CurrencyEarned = 0;

	// Reset room state
	CurrentRoom = 1;
	CurrentPerkOptions.Empty();
	RunStartTime = FPlatformTime::Seconds();

	// Transition to Running
	SetRunState(EUWRunState::Running);

	// Fire room started delegate for room 1
	const bool bBoss = IsBossRoom(CurrentRoom);
	if (bBoss)
	{
		SetRunState(EUWRunState::BossRoom);
	}

	UpdateDifficulty();
	OnRoomStarted.Broadcast(CurrentRoom, bBoss);

	UE_LOG(LogUWGameplay, Log, TEXT("UWRunManagerSubsystem: Run started (seed=%d, rooms=%d, difficulty_scale=%.2f)."),
		CurrentStats.RunSeed, ActiveConfig.TotalRooms, ActiveConfig.DifficultyScalePerRoom);

	return true;
}

void UUWRunManagerSubsystem::CompleteRoom()
{
	if (CurrentState != EUWRunState::Running && CurrentState != EUWRunState::BossRoom)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWRunManagerSubsystem::CompleteRoom — not in Running/BossRoom state."));
		return;
	}

	UpdateRunDuration();

	// Increment rooms cleared
	CurrentStats.RoomsCleared++;

	// Award per-room currency
	CurrentStats.CurrencyEarned += ActiveConfig.CurrencyPerRoom;

	UE_LOG(LogUWGameplay, Log, TEXT("UWRunManagerSubsystem: Room %d cleared (%d/%d)."),
		CurrentRoom, CurrentStats.RoomsCleared, ActiveConfig.TotalRooms);

	// Check if run is complete (all rooms cleared)
	if (CurrentRoom >= ActiveConfig.TotalRooms)
	{
		ExtractFromRun();
		return;
	}

	// Transition to perk selection between rooms
	SetRunState(EUWRunState::PerkSelect);
	GeneratePerkOptions();
}

void UUWRunManagerSubsystem::AdvanceToNextRoom()
{
	if (CurrentState != EUWRunState::PerkSelect && CurrentState != EUWRunState::Running
		&& CurrentState != EUWRunState::BossRoom)
	{
		UE_LOG(LogUWGameplay, Warning,
			TEXT("UWRunManagerSubsystem::AdvanceToNextRoom — invalid state for advancement (state=%d)."),
			static_cast<int32>(CurrentState));
		return;
	}

	CurrentRoom++;
	CurrentPerkOptions.Empty();

	// Check if this is a boss room
	const bool bBoss = IsBossRoom(CurrentRoom);
	const EUWRunState NextState = bBoss ? EUWRunState::BossRoom : EUWRunState::Running;
	SetRunState(NextState);

	UpdateDifficulty();
	OnRoomStarted.Broadcast(CurrentRoom, bBoss);

	UE_LOG(LogUWGameplay, Log, TEXT("UWRunManagerSubsystem: Advancing to room %d/%d (boss=%s, difficulty=%.2f)."),
		CurrentRoom, ActiveConfig.TotalRooms, bBoss ? TEXT("yes") : TEXT("no"), GetDifficultyMultiplier());
}

TArray<FUWPerkOption> UUWRunManagerSubsystem::GeneratePerkOptions()
{
	CurrentPerkOptions.Empty();

	const TArray<FUWPerkOption>& Pool = ActiveConfig.PerkPool;
	if (Pool.Num() == 0)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWRunManagerSubsystem::GeneratePerkOptions — perk pool is empty."));
		return CurrentPerkOptions;
	}

	const int32 NumToSelect = FMath::Min(ActiveConfig.PerksPerChoice, Pool.Num());

	// Build a weighted candidate list, excluding perks the player already has
	// (no duplicate perks within a single run)
	TArray<int32> CandidateIndices;
	TArray<float> CandidateWeights;
	CandidateIndices.Reserve(Pool.Num());
	CandidateWeights.Reserve(Pool.Num());

	for (int32 i = 0; i < Pool.Num(); ++i)
	{
		// Skip perks already chosen this run
		if (CurrentStats.ChosenPerks.Contains(Pool[i].PerkID))
		{
			continue;
		}
		CandidateIndices.Add(i);
		CandidateWeights.Add(Pool[i].SelectionWeight);
	}

	if (CandidateIndices.Num() == 0)
	{
		// All perks already chosen — re-allow duplicates
		for (int32 i = 0; i < Pool.Num(); ++i)
		{
			CandidateIndices.Add(i);
			CandidateWeights.Add(Pool[i].SelectionWeight);
		}
	}

	// Weighted random selection without replacement
	const int32 ActualNum = FMath::Min(NumToSelect, CandidateIndices.Num());
	for (int32 Selected = 0; Selected < ActualNum; ++Selected)
	{
		// Compute total weight of remaining candidates
		float TotalWeight = 0.f;
		for (int32 i = Selected; i < CandidateIndices.Num(); ++i)
		{
			TotalWeight += CandidateWeights[i];
		}

		if (TotalWeight <= 0.f)
		{
			break;
		}

		// Roll a random value in [0, TotalWeight)
		float Roll = RunRandom.FRandRange(0.f, TotalWeight);
		int32 ChosenIdx = Selected; // default to first remaining

		float Accumulated = 0.f;
		for (int32 i = Selected; i < CandidateIndices.Num(); ++i)
		{
			Accumulated += CandidateWeights[i];
			if (Roll < Accumulated)
			{
				ChosenIdx = i;
				break;
			}
		}

		// Swap the chosen candidate to the "selected" region
		if (ChosenIdx != Selected)
		{
			CandidateIndices.Swap(Selected, ChosenIdx);
			CandidateWeights.Swap(Selected, ChosenIdx);
		}

		CurrentPerkOptions.Add(Pool[CandidateIndices[Selected]]);
	}

	OnPerkOptionsGenerated.Broadcast(CurrentPerkOptions);

	UE_LOG(LogUWGameplay, Log, TEXT("UWRunManagerSubsystem: Generated %d perk options from pool of %d."),
		CurrentPerkOptions.Num(), Pool.Num());

	return CurrentPerkOptions;
}

bool UUWRunManagerSubsystem::SelectPerk(int32 OptionIndex)
{
	if (CurrentState != EUWRunState::PerkSelect)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWRunManagerSubsystem::SelectPerk — not in PerkSelect state."));
		return false;
	}

	if (!CurrentPerkOptions.IsValidIndex(OptionIndex))
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWRunManagerSubsystem::SelectPerk — invalid index %d (options=%d)."),
			OptionIndex, CurrentPerkOptions.Num());
		return false;
	}

	const FUWPerkOption& ChosenPerk = CurrentPerkOptions[OptionIndex];

	// Apply GAS effect
	const bool bApplied = ApplyPerkEffect(ChosenPerk);
	if (!bApplied && ChosenPerk.Effect)
	{
		UE_LOG(LogUWGameplay, Warning,
			TEXT("UWRunManagerSubsystem::SelectPerk — failed to apply GAS effect for perk '%s'."),
			*ChosenPerk.PerkID.ToString());
		// We still proceed — the perk might not have a GAS effect (pure stat/cosmetic)
	}

	// Record in stats
	CurrentStats.ChosenPerks.Add(ChosenPerk.PerkID);

	// Fire delegate
	OnPerkSelected.Broadcast(ChosenPerk);

	UE_LOG(LogUWGameplay, Log, TEXT("UWRunManagerSubsystem: Perk '%s' selected (rarity=%d)."),
		*ChosenPerk.PerkID.ToString(), ChosenPerk.Rarity);

	// Advance to next room
	AdvanceToNextRoom();
	return true;
}

void UUWRunManagerSubsystem::OnPlayerDeath()
{
	if (CurrentState != EUWRunState::Running && CurrentState != EUWRunState::BossRoom)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWRunManagerSubsystem::OnPlayerDeath — not in a combat state."));
		return;
	}

	UpdateRunDuration();
	CurrentStats.bSuccessful = false;

	SetRunState(EUWRunState::Death);

	UE_LOG(LogUWGameplay, Log, TEXT("UWRunManagerSubsystem: Player died on room %d/%d (duration=%.1fs)."),
		CurrentRoom, ActiveConfig.TotalRooms, CurrentStats.RunDuration);
}

void UUWRunManagerSubsystem::ExtractFromRun()
{
	if (CurrentState != EUWRunState::Running && CurrentState != EUWRunState::BossRoom
		&& CurrentState != EUWRunState::PerkSelect)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWRunManagerSubsystem::ExtractFromRun — not in an extractable state."));
		return;
	}

	UpdateRunDuration();
	CurrentStats.bSuccessful = true;

	// Award extraction bonus
	CurrentStats.CurrencyEarned += ActiveConfig.ExtractionBonus;

	SetRunState(EUWRunState::Extraction);

	UE_LOG(LogUWGameplay, Log, TEXT("UWRunManagerSubsystem: Extraction successful! Rooms=%d, Duration=%.1fs, Currency=%d."),
		CurrentStats.RoomsCleared, CurrentStats.RunDuration, CurrentStats.CurrencyEarned);
}

void UUWRunManagerSubsystem::EndRun()
{
	if (CurrentState != EUWRunState::Death && CurrentState != EUWRunState::Extraction)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWRunManagerSubsystem::EndRun — must be in Death or Extraction state."));
		return;
	}

	UpdateRunDuration();

	// Apply run results to meta-progression
	ApplyRunToMetaProgression();

	// Save meta-progression
	SaveMetaProgression();

	// Fire completion delegate
	OnRunCompleted.Broadcast(CurrentStats);

	// Transition to summary
	SetRunState(EUWRunState::Summary);

	UE_LOG(LogUWGameplay, Log,
		TEXT("UWRunManagerSubsystem: Run ended (success=%s, rooms=%d/%d, kills=%d, currency=%d, totalRuns=%d)."),
		CurrentStats.bSuccessful ? TEXT("YES") : TEXT("NO"),
		CurrentStats.RoomsCleared, ActiveConfig.TotalRooms,
		CurrentStats.EnemiesKilled, CurrentStats.CurrencyEarned,
		MetaProgress.TotalRuns);
}

void UUWRunManagerSubsystem::AbandonRun()
{
	if (!IsRunActive())
	{
		return;
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWRunManagerSubsystem: Run abandoned on room %d."), CurrentRoom);

	CurrentRoom = 0;
	CurrentPerkOptions.Empty();
	SetRunState(EUWRunState::None);
}

// ============================================================================
// Stat Tracking
// ============================================================================

void UUWRunManagerSubsystem::RecordEnemyKill(int32 Count)
{
	if (!IsRunActive())
	{
		return;
	}
	CurrentStats.EnemiesKilled += FMath::Max(0, Count);
}

void UUWRunManagerSubsystem::RecordDamageDealt(float Amount)
{
	if (!IsRunActive())
	{
		return;
	}
	CurrentStats.DamageDealt += FMath::Max(0.f, Amount);
}

void UUWRunManagerSubsystem::RecordDamageTaken(float Amount)
{
	if (!IsRunActive())
	{
		return;
	}
	CurrentStats.DamageTaken += FMath::Max(0.f, Amount);
}

// ============================================================================
// Queries
// ============================================================================

float UUWRunManagerSubsystem::GetDifficultyMultiplier() const
{
	if (!IsRunActive())
	{
		return 1.0f;
	}
	return 1.0f + (static_cast<float>(CurrentRoom - 1) * ActiveConfig.DifficultyScalePerRoom);
}

bool UUWRunManagerSubsystem::IsRunActive() const
{
	return CurrentState != EUWRunState::None && CurrentState != EUWRunState::Summary;
}

bool UUWRunManagerSubsystem::IsCurrentRoomBoss() const
{
	return CurrentState == EUWRunState::BossRoom;
}

// ============================================================================
// Meta-Progression
// ============================================================================

bool UUWRunManagerSubsystem::SaveMetaProgression()
{
	if (ActiveSaveSlot.IsNone())
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWRunManagerSubsystem::SaveMetaProgression — no save slot configured."));
		return false;
	}

	UUWRunMetaSaveGame* SaveObj = NewObject<UUWRunMetaSaveGame>();
	if (!SaveObj)
	{
		return false;
	}

	SaveObj->MetaProgression = MetaProgress;

	const FString SlotName = ActiveSaveSlot.ToString();
	const bool bSuccess = UGameplayStatics::SaveGameToSlot(SaveObj, SlotName, 0);

	if (bSuccess)
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWRunManagerSubsystem: Meta-progression saved to slot '%s'."), *SlotName);
	}
	else
	{
		UE_LOG(LogUWGameplay, Error, TEXT("UWRunManagerSubsystem: Failed to save meta-progression to slot '%s'."), *SlotName);
	}

	return bSuccess;
}

bool UUWRunManagerSubsystem::LoadMetaProgression()
{
	if (ActiveSaveSlot.IsNone())
	{
		// Use default slot name
		ActiveSaveSlot = FName("MetaProgression");
	}

	const FString SlotName = ActiveSaveSlot.ToString();

	if (!UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		UE_LOG(LogUWGameplay, Log, TEXT("UWRunManagerSubsystem: No meta-progression save found at '%s'. Starting fresh."), *SlotName);
		MetaProgress = FUWMetaProgression();
		bMetaLoaded = true;
		return true;
	}

	USaveGame* LoadedGame = UGameplayStatics::LoadGameFromSlot(SlotName, 0);
	UUWRunMetaSaveGame* MetaSave = Cast<UUWRunMetaSaveGame>(LoadedGame);
	if (!MetaSave)
	{
		UE_LOG(LogUWGameplay, Error, TEXT("UWRunManagerSubsystem: Failed to load meta-progression from slot '%s'."), *SlotName);
		MetaProgress = FUWMetaProgression();
		bMetaLoaded = true;
		return false;
	}

	MetaProgress = MetaSave->MetaProgression;
	bMetaLoaded = true;

	UE_LOG(LogUWGameplay, Log,
		TEXT("UWRunManagerSubsystem: Meta-progression loaded (runs=%d, successful=%d, currency=%d, perks=%d, upgrades=%d)."),
		MetaProgress.TotalRuns, MetaProgress.SuccessfulRuns, MetaProgress.MetaCurrency,
		MetaProgress.UnlockedPerks.Num(), MetaProgress.PermanentUpgrades.Num());

	return true;
}

bool UUWRunManagerSubsystem::UnlockPerk(FName PerkID, int32 Cost)
{
	if (PerkID.IsNone())
	{
		return false;
	}

	if (MetaProgress.UnlockedPerks.Contains(PerkID))
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWRunManagerSubsystem::UnlockPerk — perk '%s' already unlocked."),
			*PerkID.ToString());
		return false;
	}

	if (Cost > 0 && MetaProgress.MetaCurrency < Cost)
	{
		UE_LOG(LogUWGameplay, Warning,
			TEXT("UWRunManagerSubsystem::UnlockPerk — not enough currency (%d < %d) for perk '%s'."),
			MetaProgress.MetaCurrency, Cost, *PerkID.ToString());
		return false;
	}

	MetaProgress.MetaCurrency -= Cost;
	MetaProgress.UnlockedPerks.Add(PerkID);

	OnMetaProgressionUpdated.Broadcast(MetaProgress);
	SaveMetaProgression();

	UE_LOG(LogUWGameplay, Log, TEXT("UWRunManagerSubsystem: Perk '%s' unlocked (cost=%d, remaining=%d)."),
		*PerkID.ToString(), Cost, MetaProgress.MetaCurrency);

	return true;
}

bool UUWRunManagerSubsystem::PurchaseUpgrade(FName UpgradeID, int32 Cost)
{
	if (UpgradeID.IsNone())
	{
		return false;
	}

	if (Cost > 0 && MetaProgress.MetaCurrency < Cost)
	{
		UE_LOG(LogUWGameplay, Warning,
			TEXT("UWRunManagerSubsystem::PurchaseUpgrade — not enough currency (%d < %d) for '%s'."),
			MetaProgress.MetaCurrency, Cost, *UpgradeID.ToString());
		return false;
	}

	MetaProgress.MetaCurrency -= Cost;

	int32& Level = MetaProgress.PermanentUpgrades.FindOrAdd(UpgradeID);
	Level++;

	OnMetaProgressionUpdated.Broadcast(MetaProgress);
	SaveMetaProgression();

	UE_LOG(LogUWGameplay, Log, TEXT("UWRunManagerSubsystem: Upgrade '%s' purchased (level=%d, cost=%d)."),
		*UpgradeID.ToString(), Level, Cost);

	return true;
}

bool UUWRunManagerSubsystem::IsPerkUnlocked(FName PerkID) const
{
	return MetaProgress.UnlockedPerks.Contains(PerkID);
}

int32 UUWRunManagerSubsystem::GetUpgradeLevel(FName UpgradeID) const
{
	if (const int32* Level = MetaProgress.PermanentUpgrades.Find(UpgradeID))
	{
		return *Level;
	}
	return 0;
}

void UUWRunManagerSubsystem::ResetMetaProgression()
{
	MetaProgress = FUWMetaProgression();
	SaveMetaProgression();
	OnMetaProgressionUpdated.Broadcast(MetaProgress);

	UE_LOG(LogUWGameplay, Log, TEXT("UWRunManagerSubsystem: Meta-progression reset."));
}

// ============================================================================
// Internal Helpers
// ============================================================================

void UUWRunManagerSubsystem::SetRunState(EUWRunState NewState)
{
	if (CurrentState == NewState)
	{
		return;
	}

	const EUWRunState OldState = CurrentState;
	CurrentState = NewState;

	OnRunStateChanged.Broadcast(OldState, NewState);

	UE_LOG(LogUWGameplay, Verbose, TEXT("UWRunManagerSubsystem: State %d -> %d"),
		static_cast<int32>(OldState), static_cast<int32>(NewState));
}

void UUWRunManagerSubsystem::UpdateDifficulty()
{
	const float NewMultiplier = GetDifficultyMultiplier();
	OnDifficultyChanged.Broadcast(NewMultiplier);
}

int32 UUWRunManagerSubsystem::CalculateRunReward() const
{
	int32 Reward = CurrentStats.CurrencyEarned;

	// Boss rooms give extra currency
	if (ActiveConfig.BossRoomInterval > 0)
	{
		const int32 BossesCleared = CurrentStats.RoomsCleared / ActiveConfig.BossRoomInterval;
		Reward += BossesCleared * ActiveConfig.CurrencyPerRoom * 2;
	}

	return FMath::Max(0, Reward);
}

void UUWRunManagerSubsystem::ApplyRunToMetaProgression()
{
	MetaProgress.TotalRuns++;

	if (CurrentStats.bSuccessful)
	{
		MetaProgress.SuccessfulRuns++;
	}

	// Award calculated meta-currency
	const int32 Reward = CalculateRunReward();
	MetaProgress.MetaCurrency += Reward;

	// Update best records
	if (CurrentStats.RoomsCleared > MetaProgress.BestRoomsCleared)
	{
		MetaProgress.BestRoomsCleared = CurrentStats.RoomsCleared;
	}

	if (CurrentStats.bSuccessful)
	{
		if (MetaProgress.BestRunTime <= 0.f || CurrentStats.RunDuration < MetaProgress.BestRunTime)
		{
			MetaProgress.BestRunTime = CurrentStats.RunDuration;
		}
	}

	MetaProgress.TotalEnemiesKilled += CurrentStats.EnemiesKilled;

	OnMetaProgressionUpdated.Broadcast(MetaProgress);

	UE_LOG(LogUWGameplay, Log,
		TEXT("UWRunManagerSubsystem: Meta-progression updated — currency earned=%d, total=%d, total_runs=%d."),
		Reward, MetaProgress.MetaCurrency, MetaProgress.TotalRuns);
}

UAbilitySystemComponent* UUWRunManagerSubsystem::GetLocalPlayerASC() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC)
	{
		return nullptr;
	}

	APawn* Pawn = PC->GetPawn();
	if (!Pawn)
	{
		return nullptr;
	}

	// Try the AbilitySystemGlobals route first (handles ASC on PlayerState, etc.)
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
	if (ASC)
	{
		return ASC;
	}

	// Fallback: try directly finding the component on the pawn
	return Pawn->FindComponentByClass<UAbilitySystemComponent>();
}

bool UUWRunManagerSubsystem::ApplyPerkEffect(const FUWPerkOption& Perk)
{
	if (!Perk.Effect)
	{
		// No effect to apply — this is valid (perk might be cosmetic or handled externally)
		return true;
	}

	UAbilitySystemComponent* ASC = GetLocalPlayerASC();
	if (!ASC)
	{
		UE_LOG(LogUWGameplay, Warning,
			TEXT("UWRunManagerSubsystem::ApplyPerkEffect — no ASC found on local player for perk '%s'."),
			*Perk.PerkID.ToString());
		return false;
	}

	// Create the effect context
	FGameplayEffectContextHandle EffectContext = ASC->MakeEffectContext();
	EffectContext.AddSourceObject(this);

	// Create the spec and apply
	const FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(Perk.Effect, 1.0f, EffectContext);
	if (!SpecHandle.IsValid())
	{
		UE_LOG(LogUWGameplay, Warning,
			TEXT("UWRunManagerSubsystem::ApplyPerkEffect — failed to create effect spec for perk '%s'."),
			*Perk.PerkID.ToString());
		return false;
	}

	const FActiveGameplayEffectHandle ActiveHandle = ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
	const bool bSuccess = ActiveHandle.IsValid();

	if (bSuccess)
	{
		UE_LOG(LogUWGameplay, Log, TEXT("UWRunManagerSubsystem: Applied GAS effect for perk '%s'."),
			*Perk.PerkID.ToString());
	}
	else
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWRunManagerSubsystem: GAS effect application failed for perk '%s'."),
			*Perk.PerkID.ToString());
	}

	return bSuccess;
}

void UUWRunManagerSubsystem::UpdateRunDuration()
{
	if (RunStartTime > 0.0)
	{
		CurrentStats.RunDuration = static_cast<float>(FPlatformTime::Seconds() - RunStartTime);
	}
}

bool UUWRunManagerSubsystem::IsBossRoom(int32 RoomIndex) const
{
	if (ActiveConfig.BossRoomInterval <= 0)
	{
		return false;
	}
	return (RoomIndex % ActiveConfig.BossRoomInterval) == 0;
}
