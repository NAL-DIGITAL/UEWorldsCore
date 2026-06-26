// Copyright NALWorlds Team. All Rights Reserved.

#include "UWMacroEconomySubsystem.h"
#include "UWPopComponent.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "TimerManager.h"

void UUWMacroEconomySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UWorld* World = GetWorld())
	{
		// Only the server simulates markets.
		if (World->IsNetMode(NM_Client))
		{
			return;
		}

		if (TickIntervalSec > 0.f)
		{
			World->GetTimerManager().SetTimer(
				TickTimer,
				FTimerDelegate::CreateUObject(this, &UUWMacroEconomySubsystem::TickMarket),
				TickIntervalSec,
				/*bLoop=*/ true);
		}
	}
}

void UUWMacroEconomySubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TickTimer);
	}

	GoodsRegistry.Reset();
	StrataRegistry.Reset();
	Supply.Reset();
	Demand.Reset();
	Prices.Reset();
	Pops.Reset();

	Super::Deinitialize();
}

bool UUWMacroEconomySubsystem::IsServerAuthority() const
{
	if (const UWorld* World = GetWorld())
	{
		return !World->IsNetMode(NM_Client);
	}
	return true;
}

void UUWMacroEconomySubsystem::LoadGoodsFromTable(UDataTable* GoodsTable)
{
	if (!GoodsTable)
	{
		return;
	}

	GoodsRegistry.Reset();

	const UScriptStruct* RowStruct = GoodsTable->GetRowStruct();
	if (!RowStruct || !RowStruct->IsChildOf(FUWGoodDef::StaticStruct()))
	{
		UE_LOG(LogTemp, Warning, TEXT("[UWMacroEconomy] LoadGoodsFromTable: DataTable row struct must be FUWGoodDef."));
		return;
	}

	for (const TPair<FName, uint8*>& Row : GoodsTable->GetRowMap())
	{
		if (const FUWGoodDef* Def = reinterpret_cast<const FUWGoodDef*>(Row.Value))
		{
			if (Def->GoodTag.IsValid())
			{
				GoodsRegistry.Add(Def->GoodTag, *Def);
				// Seed price to BasePrice if not yet known.
				if (!Prices.Contains(Def->GoodTag))
				{
					Prices.Add(Def->GoodTag, Def->BasePrice);
				}
			}
		}
	}
}

void UUWMacroEconomySubsystem::LoadStrataNeedsFromTable(UDataTable* StrataTable)
{
	if (!StrataTable)
	{
		return;
	}

	StrataRegistry.Reset();

	const UScriptStruct* RowStruct = StrataTable->GetRowStruct();
	if (!RowStruct || !RowStruct->IsChildOf(FUWStrataNeedDef::StaticStruct()))
	{
		UE_LOG(LogTemp, Warning, TEXT("[UWMacroEconomy] LoadStrataNeedsFromTable: DataTable row struct must be FUWStrataNeedDef."));
		return;
	}

	for (const TPair<FName, uint8*>& Row : StrataTable->GetRowMap())
	{
		if (const FUWStrataNeedDef* Def = reinterpret_cast<const FUWStrataNeedDef*>(Row.Value))
		{
			if (Def->StrataTag.IsValid())
			{
				StrataRegistry.Add(Def->StrataTag, *Def);
			}
		}
	}
}

void UUWMacroEconomySubsystem::RegisterPop(UUWPopComponent* PopComp)
{
	if (!PopComp)
	{
		return;
	}
	Pops.AddUnique(PopComp);
}

void UUWMacroEconomySubsystem::UnregisterPop(UUWPopComponent* PopComp)
{
	Pops.RemoveAll([PopComp](const TWeakObjectPtr<UUWPopComponent>& Ptr)
	{
		return !Ptr.IsValid() || Ptr.Get() == PopComp;
	});
}

void UUWMacroEconomySubsystem::AddSupply(FGameplayTag GoodTag, float Amount)
{
	if (!IsServerAuthority() || !GoodTag.IsValid() || Amount == 0.f)
	{
		return;
	}

	float& S = Supply.FindOrAdd(GoodTag);
	S = FMath::Max(0.f, S + Amount);
}

float UUWMacroEconomySubsystem::GetMarketPrice(FGameplayTag GoodTag) const
{
	if (const float* P = Prices.Find(GoodTag))
	{
		return *P;
	}
	if (const FUWGoodDef* Def = GoodsRegistry.Find(GoodTag))
	{
		return Def->BasePrice;
	}
	return 1.f;
}

float UUWMacroEconomySubsystem::GetSupply(FGameplayTag GoodTag) const
{
	if (const float* S = Supply.Find(GoodTag))
	{
		return *S;
	}
	return 0.f;
}

float UUWMacroEconomySubsystem::GetDemand(FGameplayTag GoodTag) const
{
	if (const float* D = Demand.Find(GoodTag))
	{
		return *D;
	}
	return 0.f;
}

void UUWMacroEconomySubsystem::GetMarketSnapshot(TArray<FUWMarketSnapshot>& OutMarkets) const
{
	OutMarkets.Reset();
	OutMarkets.Reserve(GoodsRegistry.Num());

	for (const TPair<FGameplayTag, FUWGoodDef>& GoodPair : GoodsRegistry)
	{
		FUWMarketSnapshot Snap;
		Snap.GoodTag = GoodPair.Key;
		Snap.Supply = GetSupply(GoodPair.Key);
		Snap.Demand = GetDemand(GoodPair.Key);
		Snap.Price = GetMarketPrice(GoodPair.Key);
		OutMarkets.Add(Snap);
	}
}

void UUWMacroEconomySubsystem::TickMarket()
{
	if (!IsServerAuthority())
	{
		return;
	}

	// Drop dead pop pointers.
	Pops.RemoveAll([](const TWeakObjectPtr<UUWPopComponent>& Ptr)
	{
		return !Ptr.IsValid();
	});

	RecomputeDemand();
	RecomputePrices();
}

void UUWMacroEconomySubsystem::RecomputeDemand()
{
	Demand.Reset();

	for (const TWeakObjectPtr<UUWPopComponent>& WeakPop : Pops)
	{
		const UUWPopComponent* Pop = WeakPop.Get();
		if (!Pop)
		{
			continue;
		}

		const FGameplayTag StrataTag = Pop->StrataTag;
		if (!StrataTag.IsValid() || Pop->PopSize <= 0.f)
		{
			continue;
		}

		const FUWStrataNeedDef* StrataDef = StrataRegistry.Find(StrataTag);
		if (!StrataDef)
		{
			continue;
		}

		for (const FUWNeedSubstitution& Need : StrataDef->Needs)
		{
			const int32 NumAlt = FMath::Min(Need.GoodAlternatives.Num(), Need.Weights.Num());
			if (NumAlt == 0)
			{
				continue;
			}

			// Pick the alternative with the lowest price-per-unit-of-need (price / weight).
			int32 BestIdx = INDEX_NONE;
			float BestScore = TNumericLimits<float>::Max();
			for (int32 i = 0; i < NumAlt; ++i)
			{
				const FGameplayTag GoodTag = Need.GoodAlternatives[i];
				const float Weight = Need.Weights[i];
				if (!GoodTag.IsValid() || Weight <= 0.f)
				{
					continue;
				}

				const float Price = GetMarketPrice(GoodTag);
				const float Score = Price / Weight;
				if (Score < BestScore)
				{
					BestScore = Score;
					BestIdx = i;
				}
			}

			if (BestIdx == INDEX_NONE)
			{
				continue;
			}

			const FGameplayTag ChosenGood = Need.GoodAlternatives[BestIdx];
			const float ChosenWeight = Need.Weights[BestIdx];

			// Demand in goods units = pop size / weight (more substitutable good needed if it satisfies less).
			float& D = Demand.FindOrAdd(ChosenGood);
			D += Pop->PopSize / FMath::Max(ChosenWeight, KINDA_SMALL_NUMBER);
		}
	}
}

void UUWMacroEconomySubsystem::RecomputePrices()
{
	for (const TPair<FGameplayTag, FUWGoodDef>& GoodPair : GoodsRegistry)
	{
		const FGameplayTag& GoodTag = GoodPair.Key;
		const FUWGoodDef& Def = GoodPair.Value;

		const float CurrentDemand = GetDemand(GoodTag);
		const float CurrentSupply = GetSupply(GoodTag);
		const float SafeSupply = FMath::Max(CurrentSupply, 1.f);

		const float Ratio = CurrentDemand / SafeSupply;

		// v1 elasticity model: price moves with demand/supply ratio, damped by supply elasticity.
		// Higher elasticity of demand → bigger price reaction.
		// Higher elasticity of supply → bigger damping.
		const float ResponseExp = Def.ElasticityOfDemand / FMath::Max(Def.ElasticityOfSupply, KINDA_SMALL_NUMBER);
		const float Mult = FMath::Pow(FMath::Max(Ratio, KINDA_SMALL_NUMBER), FMath::Clamp(ResponseExp, 0.01f, 4.0f));

		float NewPrice = Def.BasePrice * Mult;
		NewPrice = FMath::Clamp(NewPrice,
			Def.BasePrice * PriceFloorMult,
			Def.BasePrice * PriceCeilingMult);

		Prices.FindOrAdd(GoodTag) = NewPrice;

		// Consumption: decay supply each tick.
		if (float* S = Supply.Find(GoodTag))
		{
			*S = FMath::Max(0.f, *S * (1.f - SupplyDecayPerTick));
		}
	}
}
