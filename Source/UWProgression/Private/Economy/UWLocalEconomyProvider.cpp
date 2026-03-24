// Copyright NALWorlds Team. All Rights Reserved.

#include "Economy/UWLocalEconomyProvider.h"

UUWLocalEconomyProvider::UUWLocalEconomyProvider()
{
}

// ---------------------------------------------------------------------------
// IUWEconomyProvider
// ---------------------------------------------------------------------------

bool UUWLocalEconomyProvider::AddCurrency_Implementation(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount)
{
	if (Amount <= 0 || !CurrencyTag.IsValid())
	{
		return false;
	}

	TMap<FGameplayTag, int32>& Balances = GetOrCreatePlayerMap(PlayerID);

	int32& Current = Balances.FindOrAdd(CurrencyTag, 0);
	int32 NewAmount = Current + Amount;

	// Enforce cap
	if (const int32* Cap = CurrencyCaps.Find(CurrencyTag))
	{
		if (*Cap > 0 && NewAmount > *Cap)
		{
			NewAmount = *Cap;
		}
	}

	int32 Delta = NewAmount - Current;
	if (Delta <= 0)
	{
		return false; // Already at cap
	}

	Current = NewAmount;
	OnBalanceChanged.Broadcast(PlayerID, CurrencyTag, NewAmount, Delta);
	return true;
}

bool UUWLocalEconomyProvider::RemoveCurrency_Implementation(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount)
{
	if (Amount <= 0 || !CurrencyTag.IsValid())
	{
		return false;
	}

	TMap<FGameplayTag, int32>* Balances = PlayerBalances.Find(PlayerID);
	if (!Balances)
	{
		return false;
	}

	int32* Current = Balances->Find(CurrencyTag);
	if (!Current || *Current < Amount)
	{
		return false;
	}

	*Current -= Amount;
	OnBalanceChanged.Broadcast(PlayerID, CurrencyTag, *Current, -Amount);
	return true;
}

int32 UUWLocalEconomyProvider::GetBalance_Implementation(const FString& PlayerID, FGameplayTag CurrencyTag) const
{
	const TMap<FGameplayTag, int32>* Balances = FindPlayerMap(PlayerID);
	if (!Balances)
	{
		return 0;
	}

	const int32* Value = Balances->Find(CurrencyTag);
	return Value ? *Value : 0;
}

bool UUWLocalEconomyProvider::CanAfford_Implementation(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount) const
{
	if (Amount <= 0)
	{
		return true;
	}

	return GetBalance_Implementation(PlayerID, CurrencyTag) >= Amount;
}

EUWPurchaseResult UUWLocalEconomyProvider::PurchaseItem_Implementation(const FString& PlayerID, const FString& ItemID, FGameplayTag CurrencyTag)
{
	// Look up the item in our registry
	const TPair<FGameplayTag, int32>* ItemInfo = ShopItemRegistry.Find(ItemID);
	if (!ItemInfo)
	{
		return EUWPurchaseResult::ItemNotFound;
	}

	// If caller specified a currency, it must match the item's currency
	FGameplayTag ActualCurrency = CurrencyTag.IsValid() ? CurrencyTag : ItemInfo->Key;
	if (ActualCurrency != ItemInfo->Key)
	{
		return EUWPurchaseResult::InsufficientFunds; // Currency mismatch treated as cannot afford
	}

	int32 Price = ItemInfo->Value;
	if (!CanAfford_Implementation(PlayerID, ActualCurrency, Price))
	{
		return EUWPurchaseResult::InsufficientFunds;
	}

	if (!RemoveCurrency_Implementation(PlayerID, ActualCurrency, Price))
	{
		return EUWPurchaseResult::ServerError;
	}

	return EUWPurchaseResult::Success;
}

bool UUWLocalEconomyProvider::TransferCurrency_Implementation(const FString& FromPlayerID, const FString& ToPlayerID, FGameplayTag CurrencyTag, int32 Amount)
{
	if (Amount <= 0 || !CurrencyTag.IsValid() || FromPlayerID == ToPlayerID)
	{
		return false;
	}

	// Verify sender can afford
	if (!CanAfford_Implementation(FromPlayerID, CurrencyTag, Amount))
	{
		return false;
	}

	// Deduct from sender
	if (!RemoveCurrency_Implementation(FromPlayerID, CurrencyTag, Amount))
	{
		return false;
	}

	// Credit receiver
	if (!AddCurrency_Implementation(ToPlayerID, CurrencyTag, Amount))
	{
		// Rollback sender deduction on failure
		AddCurrency_Implementation(FromPlayerID, CurrencyTag, Amount);
		return false;
	}

	return true;
}

// ---------------------------------------------------------------------------
// Configuration helpers
// ---------------------------------------------------------------------------

void UUWLocalEconomyProvider::RegisterCurrency(FGameplayTag CurrencyTag, int32 MaxAmount)
{
	if (CurrencyTag.IsValid())
	{
		CurrencyCaps.Add(CurrencyTag, MaxAmount);
	}
}

void UUWLocalEconomyProvider::SetBalance(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount)
{
	if (!CurrencyTag.IsValid())
	{
		return;
	}

	TMap<FGameplayTag, int32>& Balances = GetOrCreatePlayerMap(PlayerID);
	int32 OldBalance = Balances.FindOrAdd(CurrencyTag, 0);
	Balances[CurrencyTag] = FMath::Max(0, Amount);

	if (OldBalance != Amount)
	{
		OnBalanceChanged.Broadcast(PlayerID, CurrencyTag, Balances[CurrencyTag], Balances[CurrencyTag] - OldBalance);
	}
}

void UUWLocalEconomyProvider::RegisterShopItem(const FString& ItemID, FGameplayTag CurrencyTag, int32 Price)
{
	if (!ItemID.IsEmpty() && CurrencyTag.IsValid() && Price >= 0)
	{
		ShopItemRegistry.Add(ItemID, TPair<FGameplayTag, int32>(CurrencyTag, Price));
	}
}

void UUWLocalEconomyProvider::ResetAll()
{
	PlayerBalances.Empty();
	CurrencyCaps.Empty();
	ShopItemRegistry.Empty();
}

// ---------------------------------------------------------------------------
// Internal
// ---------------------------------------------------------------------------

TMap<FGameplayTag, int32>& UUWLocalEconomyProvider::GetOrCreatePlayerMap(const FString& PlayerID)
{
	TMap<FGameplayTag, int32>* Existing = PlayerBalances.Find(PlayerID);
	if (Existing)
	{
		return *Existing;
	}
	return PlayerBalances.Add(PlayerID);
}

const TMap<FGameplayTag, int32>* UUWLocalEconomyProvider::FindPlayerMap(const FString& PlayerID) const
{
	return PlayerBalances.Find(PlayerID);
}
