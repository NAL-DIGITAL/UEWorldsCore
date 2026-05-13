// Copyright NALWorlds Team. All Rights Reserved.

#include "Incremental/UWIncrementalSubsystem.h"

#include "Incremental/UWIncrementalGeneratorAsset.h"

#include "Core/UWCoreDelegates.h"
#include "Stats/Stats.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"

void UUWIncrementalSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	TickAccumulator = 0.0f;
	LifetimeEarned = FUWBigNumber::Zero();
	RunEarned = FUWBigNumber::Zero();
	PrestigeCount = 0;
}

void UUWIncrementalSubsystem::Deinitialize()
{
	OnGeneratorPurchased.Clear();
	OnUpgradePurchased.Clear();
	OnResourceChanged.Clear();
	OnPrestige.Clear();
	Super::Deinitialize();
}

// --- Tickable ---

void UUWIncrementalSubsystem::Tick(float DeltaTime)
{
	if (!IsTickable())
	{
		return;
	}

	TickAccumulator += DeltaTime;
	if (TickInterval > 0.0f)
	{
		if (TickAccumulator < TickInterval)
		{
			return;
		}
		// Drain accumulated time in case the game stalled, so production
		// totals stay accurate after a long frame.
		const float Step = TickAccumulator;
		TickAccumulator = 0.0f;
		TickProduction(Step);
	}
	else
	{
		// TickInterval == 0 means tick every frame.
		const float Step = TickAccumulator;
		TickAccumulator = 0.0f;
		TickProduction(Step);
	}
}

TStatId UUWIncrementalSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWIncrementalSubsystem, STATGROUP_Tickables);
}

bool UUWIncrementalSubsystem::IsTickable() const
{
	// Skip ticks for the CDO and during early init; require at least one generator
	// or the tick is just empty bookkeeping.
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		return false;
	}
	return Generators.Num() > 0;
}

// --- Registration ---

void UUWIncrementalSubsystem::RegisterGenerator(const FUWGeneratorData& Data)
{
	if (Data.GeneratorID.IsNone())
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWIncrementalSubsystem: RegisterGenerator called with empty ID."));
		return;
	}
	Generators.Add(Data.GeneratorID, Data);
	// Make sure runtime state has at least an empty record.
	GetOrCreateGeneratorState(Data.GeneratorID);
}

void UUWIncrementalSubsystem::RegisterUpgrade(const FUWUpgradeData& Data)
{
	if (Data.UpgradeID.IsNone())
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWIncrementalSubsystem: RegisterUpgrade called with empty ID."));
		return;
	}
	Upgrades.Add(Data.UpgradeID, Data);
	if (!UpgradeStates.Contains(Data.UpgradeID))
	{
		FUWUpgradeState State;
		State.UpgradeID = Data.UpgradeID;
		UpgradeStates.Add(Data.UpgradeID, State);
	}
}

void UUWIncrementalSubsystem::RegisterFromAsset(const UUWIncrementalGeneratorAsset* Asset)
{
	if (!Asset)
	{
		return;
	}
	RegisterGenerator(Asset->Data);
	for (const FUWUpgradeData& Upgrade : Asset->UpgradePath)
	{
		RegisterUpgrade(Upgrade);
	}
}

// --- Purchases ---

FUWGeneratorState& UUWIncrementalSubsystem::GetOrCreateGeneratorState(FName GeneratorID)
{
	if (FUWGeneratorState* Existing = GeneratorStates.Find(GeneratorID))
	{
		return *Existing;
	}
	FUWGeneratorState NewState;
	NewState.GeneratorID = GeneratorID;
	return GeneratorStates.Add(GeneratorID, NewState);
}

FUWBigNumber UUWIncrementalSubsystem::ComputeBulkCost(const FUWGeneratorData& Data, int32 OwnedAlready, int32 Count) const
{
	// Geometric series: sum_{k=Owned}^{Owned+Count-1} Base * Scalar^k
	//                 = Base * Scalar^Owned * (Scalar^Count - 1) / (Scalar - 1)
	// We handle the Scalar == 1 case separately (degenerate to Base * Count).
	if (Count <= 0)
	{
		return FUWBigNumber::Zero();
	}
	if (Data.CostBase.IsZero())
	{
		return FUWBigNumber::Zero();
	}

	if (FMath::IsNearlyEqual(Data.CostScalar, 1.0))
	{
		return Data.CostBase * FUWBigNumber::FromDouble(static_cast<double>(Count));
	}

	const FUWBigNumber ScalarPowOwned = FUWBigNumber::FromDouble(Data.CostScalar).Pow(static_cast<double>(OwnedAlready));
	const FUWBigNumber ScalarPowCount = FUWBigNumber::FromDouble(Data.CostScalar).Pow(static_cast<double>(Count));
	const FUWBigNumber Numerator = ScalarPowCount - FUWBigNumber::One();
	const FUWBigNumber Denominator = FUWBigNumber::FromDouble(Data.CostScalar - 1.0);
	return Data.CostBase * ScalarPowOwned * Numerator / Denominator;
}

FUWBigNumber UUWIncrementalSubsystem::GetGeneratorCost(FName GeneratorID, int32 Count) const
{
	const FUWGeneratorData* Data = Generators.Find(GeneratorID);
	if (!Data)
	{
		return FUWBigNumber::Zero();
	}
	const FUWGeneratorState* State = GeneratorStates.Find(GeneratorID);
	const int32 Owned = State ? State->OwnedCount : 0;
	return ComputeBulkCost(*Data, Owned, Count);
}

FUWBigNumber UUWIncrementalSubsystem::GetUpgradeCost(FName UpgradeID) const
{
	const FUWUpgradeData* Data = Upgrades.Find(UpgradeID);
	if (!Data)
	{
		return FUWBigNumber::Zero();
	}
	const FUWUpgradeState* State = UpgradeStates.Find(UpgradeID);
	const int32 Level = State ? State->Level : 0;
	if (Data->MaxLevel > 0 && Level >= Data->MaxLevel)
	{
		return FUWBigNumber::Zero();
	}
	// Per-level cost scales by the upgrade's Multiplier so each level
	// roughly doubles the price when Multiplier is 2.0.
	return Data->Cost * FUWBigNumber::FromDouble(FMath::Pow(Data->Multiplier, static_cast<double>(Level)));
}

int32 UUWIncrementalSubsystem::PurchaseGenerator(FName GeneratorID, int32 Count)
{
	if (Count <= 0)
	{
		return 0;
	}
	const FUWGeneratorData* Data = Generators.Find(GeneratorID);
	if (!Data)
	{
		return 0;
	}

	FUWGeneratorState& State = GetOrCreateGeneratorState(GeneratorID);
	if (Data->MaxOwned > 0)
	{
		const int32 Available = FMath::Max(0, Data->MaxOwned - State.OwnedCount);
		Count = FMath::Min(Count, Available);
		if (Count == 0)
		{
			return 0;
		}
	}

	const FUWBigNumber TotalCost = ComputeBulkCost(*Data, State.OwnedCount, Count);
	const FName CostResource = Data->CostResource.IsNone() ? Data->ProducedResource : Data->CostResource;

	if (!TrySpendResource(CostResource, TotalCost))
	{
		return 0;
	}

	State.OwnedCount += Count;
	OnGeneratorPurchased.Broadcast(GeneratorID, State.OwnedCount);
	return Count;
}

bool UUWIncrementalSubsystem::PurchaseUpgrade(FName UpgradeID)
{
	const FUWUpgradeData* Data = Upgrades.Find(UpgradeID);
	if (!Data)
	{
		return false;
	}
	FUWUpgradeState* State = UpgradeStates.Find(UpgradeID);
	if (!State)
	{
		FUWUpgradeState Fresh;
		Fresh.UpgradeID = UpgradeID;
		State = &UpgradeStates.Add(UpgradeID, Fresh);
	}

	if (Data->MaxLevel > 0 && State->Level >= Data->MaxLevel)
	{
		return false;
	}

	const FUWBigNumber Cost = GetUpgradeCost(UpgradeID);
	FName CostResource = Data->CostResource;
	if (CostResource.IsNone())
	{
		// Fall back to the target generator's cost resource — most upgrades pay in the same currency they boost.
		if (const FUWGeneratorData* TargetGen = Generators.Find(Data->TargetGeneratorID))
		{
			CostResource = TargetGen->CostResource.IsNone() ? TargetGen->ProducedResource : TargetGen->CostResource;
		}
	}

	if (!TrySpendResource(CostResource, Cost))
	{
		return false;
	}

	State->Level += 1;
	OnUpgradePurchased.Broadcast(UpgradeID);
	return true;
}

// --- Production ---

double UUWIncrementalSubsystem::ComputeUpgradeMultiplier(FName GeneratorID) const
{
	double Multiplier = 1.0;
	for (const TPair<FName, FUWUpgradeData>& Pair : Upgrades)
	{
		if (Pair.Value.TargetGeneratorID != GeneratorID)
		{
			continue;
		}
		const FUWUpgradeState* State = UpgradeStates.Find(Pair.Key);
		if (!State || State->Level <= 0)
		{
			continue;
		}
		// Multiplier^Level — each level applies the multiplier once more.
		Multiplier *= FMath::Pow(Pair.Value.Multiplier, static_cast<double>(State->Level));
	}
	return Multiplier;
}

FUWBigNumber UUWIncrementalSubsystem::GetGeneratorPerUnitProduction(FName GeneratorID) const
{
	const FUWGeneratorData* Data = Generators.Find(GeneratorID);
	if (!Data)
	{
		return FUWBigNumber::Zero();
	}
	const double UpgradeMult = ComputeUpgradeMultiplier(GeneratorID);
	const double PrestigeMult = GetPrestigeMultiplier();
	return Data->BaseProduction * FUWBigNumber::FromDouble(UpgradeMult * PrestigeMult);
}

FUWBigNumber UUWIncrementalSubsystem::GetProductionRate(FName Resource) const
{
	FUWBigNumber Total = FUWBigNumber::Zero();
	for (const TPair<FName, FUWGeneratorData>& Pair : Generators)
	{
		if (Pair.Value.ProducedResource != Resource)
		{
			continue;
		}
		const FUWGeneratorState* State = GeneratorStates.Find(Pair.Key);
		if (!State || State->OwnedCount <= 0)
		{
			continue;
		}
		const FUWBigNumber PerUnit = GetGeneratorPerUnitProduction(Pair.Key);
		Total = Total + PerUnit * FUWBigNumber::FromDouble(static_cast<double>(State->OwnedCount));
	}
	return Total;
}

void UUWIncrementalSubsystem::TickProduction(float DeltaSeconds)
{
	if (DeltaSeconds <= 0.0f)
	{
		return;
	}

	// Bucket production per resource so subscribers see one credit per resource
	// per tick, not one per generator.
	TMap<FName, FUWBigNumber> Earned;
	for (const TPair<FName, FUWGeneratorData>& Pair : Generators)
	{
		const FUWGeneratorState* State = GeneratorStates.Find(Pair.Key);
		if (!State || State->OwnedCount <= 0)
		{
			continue;
		}
		const FUWBigNumber Rate = GetGeneratorPerUnitProduction(Pair.Key)
			* FUWBigNumber::FromDouble(static_cast<double>(State->OwnedCount));
		const FUWBigNumber Tick = Rate * FUWBigNumber::FromDouble(static_cast<double>(DeltaSeconds));
		FUWBigNumber& Slot = Earned.FindOrAdd(Pair.Value.ProducedResource);
		Slot = Slot + Tick;
	}

	// Update cooldowns regardless of whether we produced anything this tick.
	for (TPair<FName, FUWGeneratorState>& Pair : GeneratorStates)
	{
		if (Pair.Value.CooldownRemaining > 0.0)
		{
			Pair.Value.CooldownRemaining = FMath::Max(0.0, Pair.Value.CooldownRemaining - static_cast<double>(DeltaSeconds));
		}
	}

	for (const TPair<FName, FUWBigNumber>& Pair : Earned)
	{
		CreditResource(Pair.Key, Pair.Value);
		LifetimeEarned = LifetimeEarned + Pair.Value;
		RunEarned = RunEarned + Pair.Value;
	}
}

bool UUWIncrementalSubsystem::ApplyManualClick(FName GeneratorID, double ClickPower)
{
	const FUWGeneratorData* Data = Generators.Find(GeneratorID);
	if (!Data)
	{
		return false;
	}
	FUWGeneratorState& State = GetOrCreateGeneratorState(GeneratorID);
	if (State.CooldownRemaining > 0.0)
	{
		return false;
	}
	if (Data->ManualCooldown > 0.0)
	{
		State.CooldownRemaining = Data->ManualCooldown;
	}

	// Click amount = per-unit production * click power. Owned count doesn't
	// factor in — manual clicks are deliberately scaled by power so they stay
	// meaningful in the early game without trivialising the late game.
	const FUWBigNumber Amount = GetGeneratorPerUnitProduction(GeneratorID)
		* FUWBigNumber::FromDouble(FMath::Max(0.0, ClickPower));
	if (Amount.IsZero())
	{
		return false;
	}
	CreditResource(Data->ProducedResource, Amount);
	LifetimeEarned = LifetimeEarned + Amount;
	RunEarned = RunEarned + Amount;
	return true;
}

// --- Prestige ---

FUWBigNumber UUWIncrementalSubsystem::CalculatePrestigeReward() const
{
	if (LifetimeEarned <= PrestigeMinimumLifetime)
	{
		return FUWBigNumber::Zero();
	}
	if (LifetimeEarned.IsZero())
	{
		return FUWBigNumber::Zero();
	}
	// pow(Lifetime, root) / scale, with results below 1 treated as no reward.
	const FUWBigNumber Raw = LifetimeEarned.Pow(PrestigeRoot)
		/ FUWBigNumber::FromDouble(PrestigeScale);
	if (Raw < FUWBigNumber::One())
	{
		return FUWBigNumber::Zero();
	}
	return Raw;
}

FUWBigNumber UUWIncrementalSubsystem::DoPrestige()
{
	const FUWBigNumber Reward = CalculatePrestigeReward();
	if (Reward.IsZero())
	{
		return FUWBigNumber::Zero();
	}

	// Award currency
	bool bFound = false;
	for (FUWPrestigeCurrency& Currency : PrestigeCurrencies)
	{
		if (Currency.CurrencyID == PrestigeCurrencyID)
		{
			Currency.Amount = Currency.Amount + Reward;
			bFound = true;
			break;
		}
	}
	if (!bFound)
	{
		FUWPrestigeCurrency NewCurrency;
		NewCurrency.CurrencyID = PrestigeCurrencyID;
		NewCurrency.Amount = Reward;
		PrestigeCurrencies.Add(NewCurrency);
	}

	// Reset run-scoped state. We keep LifetimeEarned and PrestigeCurrencies.
	for (TPair<FName, FUWGeneratorState>& Pair : GeneratorStates)
	{
		Pair.Value.OwnedCount = 0;
		Pair.Value.CooldownRemaining = 0.0;
	}
	for (TPair<FName, FUWUpgradeState>& Pair : UpgradeStates)
	{
		Pair.Value.Level = 0;
	}
	// Internal resource pool resets too — players start the next run broke.
	InternalResourcePool.Reset();
	RunEarned = FUWBigNumber::Zero();
	PrestigeCount += 1;

	OnPrestige.Broadcast(PrestigeCount, Reward);
	return Reward;
}

double UUWIncrementalSubsystem::GetPrestigeMultiplier() const
{
	for (const FUWPrestigeCurrency& Currency : PrestigeCurrencies)
	{
		if (Currency.CurrencyID == PrestigeCurrencyID)
		{
			// Convert to double for the multiplier. Caps at DBL_MAX implicitly via ToDouble.
			return 1.0 + PrestigePerPointMultiplier * Currency.Amount.ToDouble();
		}
	}
	return 1.0;
}

FUWBigNumber UUWIncrementalSubsystem::GetPrestigeCurrency(FName CurrencyID) const
{
	for (const FUWPrestigeCurrency& Currency : PrestigeCurrencies)
	{
		if (Currency.CurrencyID == CurrencyID)
		{
			return Currency.Amount;
		}
	}
	return FUWBigNumber::Zero();
}

FUWGeneratorState UUWIncrementalSubsystem::GetGeneratorState(FName GeneratorID) const
{
	if (const FUWGeneratorState* State = GeneratorStates.Find(GeneratorID))
	{
		return *State;
	}
	FUWGeneratorState Empty;
	Empty.GeneratorID = GeneratorID;
	return Empty;
}

// --- Resource Flow ---

bool UUWIncrementalSubsystem::TrySpendResource(FName Resource, const FUWBigNumber& Amount)
{
	if (Amount.IsZero())
	{
		return true;
	}
	if (Amount.IsNegative())
	{
		// Spending a negative amount is a credit; route through CreditResource.
		CreditResource(Resource, Amount.Negated());
		return true;
	}

	// First, try the external economy bridge if one is bound.
	if (FUWCoreDelegates::OnGivePlayerCurrency.IsBound())
	{
		const double AmountD = Amount.ToDouble();
		// int64 has limited range (~9.2e18). For huge BigNumber spends we'd lose precision —
		// fall back to the internal pool in that case.
		if (AmountD <= static_cast<double>(MAX_int64))
		{
			const int64 AmountI64 = static_cast<int64>(AmountD);
			if (FUWCoreDelegates::OnGivePlayerCurrency.Execute(Resource, -AmountI64))
			{
				OnResourceChanged.Broadcast(Resource, Amount.Negated());
				return true;
			}
			return false;
		}
		// Else: fall through to the internal pool path. Logged once for visibility.
		UE_LOG(LogTemp, Verbose,
			TEXT("UUWIncrementalSubsystem: spend amount %s exceeds int64; routing through internal pool."),
			*Amount.ToString());
	}

	// Internal pool path.
	FUWBigNumber& Pool = InternalResourcePool.FindOrAdd(Resource);
	if (Pool < Amount)
	{
		return false;
	}
	Pool = Pool - Amount;
	OnResourceChanged.Broadcast(Resource, Amount.Negated());
	return true;
}

void UUWIncrementalSubsystem::CreditResource(FName Resource, const FUWBigNumber& Amount)
{
	if (Amount.IsZero())
	{
		return;
	}
	// Also accrue to the internal pool so generator-bought purchases work even
	// without an external economy.
	FUWBigNumber& Pool = InternalResourcePool.FindOrAdd(Resource);
	Pool = Pool + Amount;
	OnResourceChanged.Broadcast(Resource, Amount);
}

// --- Save/Load ---

FUWIncrementalSaveState UUWIncrementalSubsystem::SaveState() const
{
	FUWIncrementalSaveState Out;
	Out.Generators.Reserve(GeneratorStates.Num());
	for (const TPair<FName, FUWGeneratorState>& Pair : GeneratorStates)
	{
		Out.Generators.Add(Pair.Value);
	}
	Out.Upgrades.Reserve(UpgradeStates.Num());
	for (const TPair<FName, FUWUpgradeState>& Pair : UpgradeStates)
	{
		Out.Upgrades.Add(Pair.Value);
	}
	Out.PrestigeCurrencies = PrestigeCurrencies;
	Out.LifetimeEarned = LifetimeEarned;
	Out.RunEarned = RunEarned;
	Out.PrestigeCount = PrestigeCount;
	return Out;
}

void UUWIncrementalSubsystem::LoadState(const FUWIncrementalSaveState& State)
{
	GeneratorStates.Reset();
	for (const FUWGeneratorState& S : State.Generators)
	{
		// Reset cooldowns at load time — leftover cooldown after a long offline
		// pause would feel like a bug to the player.
		FUWGeneratorState Copy = S;
		Copy.CooldownRemaining = 0.0;
		GeneratorStates.Add(Copy.GeneratorID, Copy);
	}
	UpgradeStates.Reset();
	for (const FUWUpgradeState& U : State.Upgrades)
	{
		UpgradeStates.Add(U.UpgradeID, U);
	}
	PrestigeCurrencies = State.PrestigeCurrencies;
	LifetimeEarned = State.LifetimeEarned;
	RunEarned = State.RunEarned;
	PrestigeCount = State.PrestigeCount;
}

void UUWIncrementalSubsystem::WriteSaveData(FMemoryWriter& Ar)
{
	FUWIncrementalSaveState State = SaveState();

	// Hand-roll the serialization rather than relying on default struct serialize so
	// older saves don't tear the format open if we add fields.
	int32 GenCount = State.Generators.Num();
	Ar << GenCount;
	for (FUWGeneratorState& G : State.Generators)
	{
		Ar << G.GeneratorID;
		Ar << G.OwnedCount;
		Ar << G.UpgradeLevel;
		Ar << G.CooldownRemaining;
	}

	int32 UpgCount = State.Upgrades.Num();
	Ar << UpgCount;
	for (FUWUpgradeState& U : State.Upgrades)
	{
		Ar << U.UpgradeID;
		Ar << U.Level;
	}

	int32 PrestigeNum = State.PrestigeCurrencies.Num();
	Ar << PrestigeNum;
	for (FUWPrestigeCurrency& P : State.PrestigeCurrencies)
	{
		Ar << P.CurrencyID;
		Ar << P.Amount;
	}

	Ar << State.LifetimeEarned;
	Ar << State.RunEarned;
	Ar << State.PrestigeCount;
}

void UUWIncrementalSubsystem::ReadSaveData(FMemoryReader& Ar)
{
	FUWIncrementalSaveState State;

	int32 GenCount = 0;
	Ar << GenCount;
	State.Generators.SetNum(GenCount);
	for (int32 i = 0; i < GenCount; ++i)
	{
		Ar << State.Generators[i].GeneratorID;
		Ar << State.Generators[i].OwnedCount;
		Ar << State.Generators[i].UpgradeLevel;
		Ar << State.Generators[i].CooldownRemaining;
	}

	int32 UpgCount = 0;
	Ar << UpgCount;
	State.Upgrades.SetNum(UpgCount);
	for (int32 i = 0; i < UpgCount; ++i)
	{
		Ar << State.Upgrades[i].UpgradeID;
		Ar << State.Upgrades[i].Level;
	}

	int32 PrestigeNum = 0;
	Ar << PrestigeNum;
	State.PrestigeCurrencies.SetNum(PrestigeNum);
	for (int32 i = 0; i < PrestigeNum; ++i)
	{
		Ar << State.PrestigeCurrencies[i].CurrencyID;
		Ar << State.PrestigeCurrencies[i].Amount;
	}

	Ar << State.LifetimeEarned;
	Ar << State.RunEarned;
	Ar << State.PrestigeCount;

	LoadState(State);
}
