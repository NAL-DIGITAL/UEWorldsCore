// Copyright NALWorlds Team. All Rights Reserved.

#include "Economy/UWEconomySubsystem.h"
#include "Economy/UWLocalEconomyProvider.h"
#include "Economy/UWEconomyProvider.h"
#include "Economy/UWEconomySettings.h"
#include "Avatar/UWAvatarSubsystem.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Save/UWSaveGame.h"
#include "Progression/UWLevelingComponent.h"
#include "UWProgression.h"

void UUWEconomySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	InitializeCurrencies();
	InitializeShop();
	InitializeDailyRewards();
	InitializeSubscriptions();
	LoadData();

	// [C3] Daily spend limit is persisted to save game to prevent restart bypass.
	// However, a determined attacker could edit the local save file. For real-money
	// credits, server-side enforcement via the worlds-service /api/v1/economy/purchase
	// endpoint is required. See EconomyConfig.max_daily_spend in settings.yml.
	if (EconomyMode == EUWEconomyMode::Local)
	{
		UE_LOG(LogUWProgression, Warning,
			TEXT("[C3] Daily spend limit (%.0f) is enforced client-side with save persistence. "
				 "Server-side enforcement required for real-money production deployments."),
			UUWEconomySettings::Get()->MaxDailySpend);
	}

	// Create default local provider
	DefaultLocalProvider = NewObject<UUWLocalEconomyProvider>(this);
	EconomyProvider.SetInterface(Cast<IUWEconomyProvider>(DefaultLocalProvider));
	EconomyProvider.SetObject(DefaultLocalProvider);
	EconomyMode = EUWEconomyMode::Local;

	// Sync existing currency definitions into the local provider
	for (const auto& Pair : Currencies)
	{
		FGameplayTag Tag = FGameplayTag::RequestGameplayTag(Pair.Key, false);
		if (Tag.IsValid())
		{
			DefaultLocalProvider->RegisterCurrency(Tag, static_cast<int32>(Pair.Value.MaxAmount));
		}
	}

	// Sync existing balances into the local provider
	FString LocalPID = GetLocalPlayerID();
	for (const FUWCurrencyBalance& Balance : CurrencyBalances)
	{
		FGameplayTag Tag = FGameplayTag::RequestGameplayTag(Balance.CurrencyID, false);
		if (Tag.IsValid())
		{
			DefaultLocalProvider->SetBalance(LocalPID, Tag, static_cast<int32>(Balance.Amount));
		}
	}

	// Sync shop items into the local provider
	for (const FUWShopItem& Item : ShopItems)
	{
		if (Item.Prices.Num() > 0)
		{
			FGameplayTag Tag = FGameplayTag::RequestGameplayTag(Item.Prices[0].CurrencyID, false);
			if (Tag.IsValid())
			{
				DefaultLocalProvider->RegisterShopItem(Item.ItemID, Tag, static_cast<int32>(Item.Prices[0].Amount));
			}
		}
	}
}

void UUWEconomySubsystem::Deinitialize()
{
	SaveData();
	Super::Deinitialize();
}

int64 UUWEconomySubsystem::GetCurrencyBalance(FName CurrencyID) const
{
	// Try provider first
	if (EconomyProvider.GetObject())
	{
		FGameplayTag Tag = FGameplayTag::RequestGameplayTag(CurrencyID, false);
		if (Tag.IsValid())
		{
			return static_cast<int64>(IUWEconomyProvider::Execute_GetBalance(EconomyProvider.GetObject(), GetLocalPlayerID(), Tag));
		}
	}

	// Fallback to direct storage
	if (const FUWCurrencyBalance* Balance = FindBalance(CurrencyID))
	{
		return Balance->Amount;
	}
	return 0;
}

bool UUWEconomySubsystem::CanAffordAny(const TArray<FUWPrice>& Prices) const
{
	if (Prices.Num() == 0)
	{
		return true; // Free item
	}

	for (const FUWPrice& Price : Prices)
	{
		if (GetCurrencyBalance(Price.CurrencyID) >= Price.Amount)
		{
			return true;
		}
	}
	return false;
}

bool UUWEconomySubsystem::CanAffordAll(const TArray<FUWPrice>& Prices) const
{
	if (Prices.Num() == 0)
	{
		return true; // Free item
	}

	for (const FUWPrice& Price : Prices)
	{
		if (GetCurrencyBalance(Price.CurrencyID) < Price.Amount)
		{
			return false;
		}
	}
	return true;
}

bool UUWEconomySubsystem::CanAfford(const TArray<FUWPrice>& Prices) const
{
	UE_LOG(LogTemp, Warning, TEXT("UUWEconomySubsystem::CanAfford is deprecated. Use CanAffordAny() for OR logic or CanAffordAll() for AND logic."));
	return CanAffordAny(Prices);
}

bool UUWEconomySubsystem::CanAffordPrice(const FUWPrice& Price) const
{
	return GetCurrencyBalance(Price.CurrencyID) >= Price.Amount;
}

bool UUWEconomySubsystem::AddCurrency(FName CurrencyID, int64 Amount, EUWTransactionType Reason)
{
	if (Amount <= 0)
	{
		return false;
	}

	// Delegate to provider if available
	if (EconomyProvider.GetObject())
	{
		FGameplayTag Tag = FGameplayTag::RequestGameplayTag(CurrencyID, false);
		if (Tag.IsValid())
		{
			bool bSuccess = IUWEconomyProvider::Execute_AddCurrency(
				EconomyProvider.GetObject(), GetLocalPlayerID(), Tag, static_cast<int32>(Amount));
			if (bSuccess)
			{
				// Keep local bookkeeping in sync
				FUWCurrencyBalance* Balance = FindBalance(CurrencyID);
				if (!Balance)
				{
					FUWCurrencyBalance NewBalance;
					NewBalance.CurrencyID = CurrencyID;
					CurrencyBalances.Add(NewBalance);
					Balance = &CurrencyBalances.Last();
				}

				int64 NewAmount = IUWEconomyProvider::Execute_GetBalance(
					EconomyProvider.GetObject(), GetLocalPlayerID(), Tag);
				int64 ActualGain = NewAmount - Balance->Amount;
				Balance->Amount = NewAmount;
				Balance->LifetimeEarned += FMath::Max<int64>(0, ActualGain);

				TArray<FUWCurrencyBalance> Changes;
				FUWCurrencyBalance Change;
				Change.CurrencyID = CurrencyID;
				Change.Amount = ActualGain;
				Changes.Add(Change);
				RecordTransaction(Reason, TEXT(""), Changes);

				OnCurrencyChanged.Broadcast(CurrencyID, NewAmount);
				SaveData();
			}
			return bSuccess;
		}
	}

	// Fallback: direct implementation
	FUWCurrency CurrencyDef;
	if (!GetCurrencyDefinition(CurrencyID, CurrencyDef))
	{
		return false;
	}

	FUWCurrencyBalance* Balance = FindBalance(CurrencyID);
	if (!Balance)
	{
		FUWCurrencyBalance NewBalance;
		NewBalance.CurrencyID = CurrencyID;
		CurrencyBalances.Add(NewBalance);
		Balance = &CurrencyBalances.Last();
	}

	int64 NewAmount = Balance->Amount + Amount;
	if (CurrencyDef.MaxAmount > 0 && NewAmount > CurrencyDef.MaxAmount)
	{
		NewAmount = CurrencyDef.MaxAmount;
	}

	int64 ActualGain = NewAmount - Balance->Amount;
	Balance->Amount = NewAmount;
	Balance->LifetimeEarned += ActualGain;

	TArray<FUWCurrencyBalance> Changes;
	FUWCurrencyBalance Change;
	Change.CurrencyID = CurrencyID;
	Change.Amount = ActualGain;
	Changes.Add(Change);
	RecordTransaction(Reason, TEXT(""), Changes);

	OnCurrencyChanged.Broadcast(CurrencyID, NewAmount);
	SaveData();

	return true;
}

bool UUWEconomySubsystem::RemoveCurrency(FName CurrencyID, int64 Amount, EUWTransactionType Reason)
{
	if (Amount <= 0)
	{
		return false;
	}

	// Delegate to provider if available
	if (EconomyProvider.GetObject())
	{
		FGameplayTag Tag = FGameplayTag::RequestGameplayTag(CurrencyID, false);
		if (Tag.IsValid())
		{
			bool bSuccess = IUWEconomyProvider::Execute_RemoveCurrency(
				EconomyProvider.GetObject(), GetLocalPlayerID(), Tag, static_cast<int32>(Amount));
			if (bSuccess)
			{
				// Keep local bookkeeping in sync
				FUWCurrencyBalance* Balance = FindBalance(CurrencyID);
				if (Balance)
				{
					int64 NewAmount = IUWEconomyProvider::Execute_GetBalance(
						EconomyProvider.GetObject(), GetLocalPlayerID(), Tag);
					Balance->Amount = NewAmount;
					Balance->LifetimeSpent += Amount;

					TArray<FUWCurrencyBalance> Changes;
					FUWCurrencyBalance Change;
					Change.CurrencyID = CurrencyID;
					Change.Amount = -Amount;
					Changes.Add(Change);
					RecordTransaction(Reason, TEXT(""), Changes);

					OnCurrencyChanged.Broadcast(CurrencyID, NewAmount);
					SaveData();
				}
			}
			return bSuccess;
		}
	}

	// Fallback: direct implementation
	FUWCurrencyBalance* Balance = FindBalance(CurrencyID);
	if (!Balance || Balance->Amount < Amount)
	{
		return false;
	}

	Balance->Amount -= Amount;
	Balance->LifetimeSpent += Amount;

	TArray<FUWCurrencyBalance> Changes;
	FUWCurrencyBalance Change;
	Change.CurrencyID = CurrencyID;
	Change.Amount = -Amount;
	Changes.Add(Change);
	RecordTransaction(Reason, TEXT(""), Changes);

	OnCurrencyChanged.Broadcast(CurrencyID, Balance->Amount);
	SaveData();

	return true;
}

bool UUWEconomySubsystem::GetCurrencyDefinition(FName CurrencyID, FUWCurrency& OutCurrency) const
{
	if (const FUWCurrency* Currency = Currencies.Find(CurrencyID))
	{
		OutCurrency = *Currency;
		return true;
	}
	return false;
}

TArray<FUWShopItem> UUWEconomySubsystem::GetShopItemsByCategory(EUWShopCategory Category) const
{
	TArray<FUWShopItem> Result;
	for (const FUWShopItem& Item : ShopItems)
	{
		if (Item.Category == Category)
		{
			Result.Add(Item);
		}
	}
	return Result;
}

TArray<FUWShopItem> UUWEconomySubsystem::GetFeaturedItems() const
{
	TArray<FUWShopItem> Result;
	for (const FUWShopItem& Item : ShopItems)
	{
		if (Item.bIsFeatured)
		{
			Result.Add(Item);
		}
	}
	return Result;
}

bool UUWEconomySubsystem::GetShopItem(const FString& ItemID, FUWShopItem& OutItem) const
{
	for (const FUWShopItem& Item : ShopItems)
	{
		if (Item.ItemID == ItemID)
		{
			OutItem = Item;
			return true;
		}
	}
	return false;
}

void UUWEconomySubsystem::AddShopItem(const FUWShopItem& Item)
{
	// Ignore malformed entries — an empty ItemID can never be looked up by
	// GetShopItem/PurchaseItem, so registering it would only bloat the catalog.
	if (Item.ItemID.IsEmpty())
	{
		return;
	}

	// Idempotent on ItemID: replace an existing entry in place (metadata/price
	// refresh on re-registration, e.g. map travel re-running InitGame) rather
	// than appending a duplicate the UI would render twice.
	for (FUWShopItem& Existing : ShopItems)
	{
		if (Existing.ItemID == Item.ItemID)
		{
			Existing = Item;
			return;
		}
	}

	ShopItems.Add(Item);
}

bool UUWEconomySubsystem::GetBundle(const FString& BundleID, FUWShopBundle& OutBundle) const
{
	for (const FUWShopBundle& Bundle : ShopBundles)
	{
		if (Bundle.BundleID == BundleID)
		{
			OutBundle = Bundle;
			return true;
		}
	}
	return false;
}

bool UUWEconomySubsystem::PurchaseItem(const FString& ItemID, FName PreferredCurrency)
{
	FUWShopItem Item;
	if (!GetShopItem(ItemID, Item))
	{
		OnPurchaseFailed.Broadcast(TEXT("Item not found"));
		return false;
	}

	// Check if already owned
	if (IsItemOwned(ItemID))
	{
		OnPurchaseFailed.Broadcast(TEXT("Item already owned"));
		return false;
	}

	// Check stock
	if (Item.bIsLimited && Item.StockRemaining == 0)
	{
		OnPurchaseFailed.Broadcast(TEXT("Item out of stock"));
		return false;
	}

	// Check level requirement
	if (Item.RequiredLevel > 0)
	{
		int32 PlayerLevel = 0;
		if (UWorld* World = GetGameInstance()->GetWorld())
		{
			if (APlayerController* PC = World->GetFirstPlayerController())
			{
				if (APawn* Pawn = PC->GetPawn())
				{
					if (UUWLevelingComponent* Leveling = Pawn->FindComponentByClass<UUWLevelingComponent>())
					{
						PlayerLevel = Leveling->GetCurrentLevel();
					}
				}
			}
		}
		if (PlayerLevel < Item.RequiredLevel)
		{
			OnPurchaseFailed.Broadcast(FString::Printf(TEXT("Requires level %d"), Item.RequiredLevel));
			return false;
		}
	}

	// [C2] Atomic price selection + deduction: build candidate price list ordered by preference,
	// then attempt atomic deduction for each until one succeeds. This eliminates the TOCTOU
	// race between CanAffordPrice() and RemoveCurrency() that existed in the previous version.
	TArray<const FUWPrice*> CandidatePrices;

	// First pass: preferred currency matches
	for (const FUWPrice& Price : Item.Prices)
	{
		if (!PreferredCurrency.IsNone() && Price.CurrencyID == PreferredCurrency)
		{
			CandidatePrices.Add(&Price);
		}
	}

	// Second pass: all prices (if no preferred, or preferred wasn't affordable)
	if (PreferredCurrency.IsNone())
	{
		for (const FUWPrice& Price : Item.Prices)
		{
			CandidatePrices.Add(&Price);
		}
	}
	else
	{
		// Add non-preferred as fallback
		for (const FUWPrice& Price : Item.Prices)
		{
			if (Price.CurrencyID != PreferredCurrency)
			{
				CandidatePrices.Add(&Price);
			}
		}
	}

	if (CandidatePrices.Num() == 0)
	{
		OnPurchaseFailed.Broadcast(TEXT("Item has no prices"));
		return false;
	}

	// Attempt atomic deduction for each candidate price
	const FUWPrice* SelectedPrice = nullptr;
	for (const FUWPrice* CandidatePrice : CandidatePrices)
	{
		// [H4] Enforce daily spend limit before attempting deduction
		if (!CheckDailySpendLimit(static_cast<float>(CandidatePrice->Amount)))
		{
			continue; // Try next price option
		}

		bool bDeducted = false;

		// Try provider's atomic PurchaseItem first
		if (EconomyProvider.GetObject())
		{
			FGameplayTag CurrencyTag = FGameplayTag::RequestGameplayTag(CandidatePrice->CurrencyID, false);
			if (CurrencyTag.IsValid())
			{
				EUWPurchaseResult Result = IUWEconomyProvider::Execute_PurchaseItem(
					EconomyProvider.GetObject(), GetLocalPlayerID(), ItemID, CurrencyTag);

				if (Result == EUWPurchaseResult::Success)
				{
					// Sync local bookkeeping after atomic provider deduction
					FUWCurrencyBalance* Balance = FindBalance(CandidatePrice->CurrencyID);
					if (Balance)
					{
						int64 NewAmount = IUWEconomyProvider::Execute_GetBalance(
							EconomyProvider.GetObject(), GetLocalPlayerID(), CurrencyTag);
						Balance->Amount = NewAmount;
						Balance->LifetimeSpent += CandidatePrice->Amount;
						OnCurrencyChanged.Broadcast(CandidatePrice->CurrencyID, NewAmount);
					}
					bDeducted = true;
				}
				else if (Result != EUWPurchaseResult::InsufficientFunds)
				{
					// Non-recoverable error from provider — fail immediately
					OnPurchaseFailed.Broadcast(TEXT("Purchase failed (provider error)"));
					return false;
				}
				// InsufficientFunds: fall through to try next candidate
			}
		}

		// Local fallback: RemoveCurrency atomically checks and deducts
		if (!bDeducted && !EconomyProvider.GetObject())
		{
			bDeducted = RemoveCurrency(CandidatePrice->CurrencyID, CandidatePrice->Amount, EUWTransactionType::Purchase);
		}

		if (bDeducted)
		{
			RecordDailySpend(static_cast<float>(CandidatePrice->Amount));
			SelectedPrice = CandidatePrice;
			break;
		}
	}

	if (!SelectedPrice)
	{
		OnPurchaseFailed.Broadcast(TEXT("Insufficient funds"));
		return false;
	}

	// Grant item
	GrantItem(Item);
	OwnedItems.Add(ItemID);

	// Handle limited stock
	if (Item.bIsLimited && Item.StockRemaining > 0)
	{
		for (FUWShopItem& ShopItem : ShopItems)
		{
			if (ShopItem.ItemID == ItemID)
			{
				ShopItem.StockRemaining--;
				break;
			}
		}
	}

	// Create transaction record
	FUWTransaction Transaction;
	Transaction.TransactionID = FGuid::NewGuid().ToString();
	Transaction.Type = EUWTransactionType::Purchase;
	Transaction.Status = EUWTransactionStatus::Completed;
	Transaction.ItemID = ItemID;
	Transaction.Timestamp = FDateTime::Now();
	Transaction.Description = FText::Format(NSLOCTEXT("Economy", "PurchaseDesc", "Purchased {0}"), Item.DisplayName);

	FUWCurrencyBalance Change;
	Change.CurrencyID = SelectedPrice->CurrencyID;
	Change.Amount = -SelectedPrice->Amount;
	Transaction.CurrencyChanges.Add(Change);

	TransactionHistory.Insert(Transaction, 0);

	// [M3] Cap transaction history
	while (TransactionHistory.Num() > MaxTransactionHistory)
	{
		TransactionHistory.RemoveAt(TransactionHistory.Num() - 1);
	}

	OnPurchaseCompleted.Broadcast(Transaction);
	SaveData();

	return true;
}

bool UUWEconomySubsystem::PurchaseBundle(const FString& BundleID, FName PreferredCurrency)
{
	FUWShopBundle Bundle;
	if (!GetBundle(BundleID, Bundle))
	{
		OnPurchaseFailed.Broadcast(TEXT("Bundle not found"));
		return false;
	}

	// [C2] Atomic price selection + deduction: try each candidate price atomically
	// via RemoveCurrency (which checks and deducts in one step), eliminating TOCTOU.
	TArray<const FUWPrice*> CandidatePrices;
	for (const FUWPrice& Price : Bundle.Prices)
	{
		if (!PreferredCurrency.IsNone() && Price.CurrencyID == PreferredCurrency)
		{
			CandidatePrices.Insert(&Price, 0); // Preferred currency first
		}
		else
		{
			CandidatePrices.Add(&Price);
		}
	}

	const FUWPrice* SelectedPrice = nullptr;
	for (const FUWPrice* CandidatePrice : CandidatePrices)
	{
		// [H4] Enforce daily spend limit
		if (!CheckDailySpendLimit(static_cast<float>(CandidatePrice->Amount)))
		{
			continue;
		}

		// Atomic check-and-deduct
		if (RemoveCurrency(CandidatePrice->CurrencyID, CandidatePrice->Amount, EUWTransactionType::Purchase))
		{
			RecordDailySpend(static_cast<float>(CandidatePrice->Amount));
			SelectedPrice = CandidatePrice;
			break;
		}
	}

	if (!SelectedPrice)
	{
		OnPurchaseFailed.Broadcast(TEXT("Insufficient funds"));
		return false;
	}

	// Grant all items in bundle
	for (const FString& ItemID : Bundle.ItemIDs)
	{
		FUWShopItem Item;
		if (GetShopItem(ItemID, Item))
		{
			GrantItem(Item);
			OwnedItems.Add(ItemID);
		}
	}

	// Create transaction record
	FUWTransaction Transaction;
	Transaction.TransactionID = FGuid::NewGuid().ToString();
	Transaction.Type = EUWTransactionType::Purchase;
	Transaction.Status = EUWTransactionStatus::Completed;
	Transaction.ItemID = BundleID;
	Transaction.Timestamp = FDateTime::Now();
	Transaction.Description = FText::Format(NSLOCTEXT("Economy", "BundlePurchaseDesc", "Purchased bundle {0}"), Bundle.DisplayName);

	FUWCurrencyBalance Change;
	Change.CurrencyID = SelectedPrice->CurrencyID;
	Change.Amount = -SelectedPrice->Amount;
	Transaction.CurrencyChanges.Add(Change);

	TransactionHistory.Insert(Transaction, 0);

	// [M3] Cap transaction history
	while (TransactionHistory.Num() > MaxTransactionHistory)
	{
		TransactionHistory.RemoveAt(TransactionHistory.Num() - 1);
	}

	OnPurchaseCompleted.Broadcast(Transaction);
	SaveData();

	return true;
}

bool UUWEconomySubsystem::IsItemOwned(const FString& ItemID) const
{
	return OwnedItems.Contains(ItemID);
}

void UUWEconomySubsystem::GrantItemOwnership(const FString& ItemID)
{
	// Currency-free entitlement grant (starter loadout, backend sync, rewards).
	// Idempotent and ignores empty IDs so callers can grant unconditionally.
	if (ItemID.IsEmpty() || OwnedItems.Contains(ItemID))
	{
		return;
	}
	OwnedItems.Add(ItemID);
}

void UUWEconomySubsystem::RefreshShop()
{
	// Rotate featured items locally (server integration would replace this)
	for (FUWShopItem& Item : ShopItems)
	{
		Item.bIsFeatured = false;
		Item.bIsNew = false;
	}

	// Feature up to 4 random items
	if (ShopItems.Num() > 0)
	{
		TArray<int32> Indices;
		for (int32 i = 0; i < ShopItems.Num(); i++)
		{
			Indices.Add(i);
		}
		// Simple shuffle
		for (int32 i = Indices.Num() - 1; i > 0; i--)
		{
			int32 j = FMath::RandRange(0, i);
			Indices.Swap(i, j);
		}
		int32 FeaturedCount = FMath::Min(4, Indices.Num());
		for (int32 i = 0; i < FeaturedCount; i++)
		{
			ShopItems[Indices[i]].bIsFeatured = true;
		}
	}

	OnShopRefreshed.Broadcast();
}

TArray<FUWTransaction> UUWEconomySubsystem::GetTransactionHistory(int32 Count) const
{
	TArray<FUWTransaction> Result;
	int32 Max = FMath::Min(Count, TransactionHistory.Num());
	for (int32 i = 0; i < Max; i++)
	{
		Result.Add(TransactionHistory[i]);
	}
	return Result;
}

TArray<FUWTransaction> UUWEconomySubsystem::GetTransactionsByType(EUWTransactionType Type, int32 Count) const
{
	TArray<FUWTransaction> Result;
	for (const FUWTransaction& Transaction : TransactionHistory)
	{
		if (Transaction.Type == Type)
		{
			Result.Add(Transaction);
			if (Result.Num() >= Count)
			{
				break;
			}
		}
	}
	return Result;
}

bool UUWEconomySubsystem::CreateTradeOffer(const FString& ReceiverID, const TArray<FName>& OfferedItems,
	const TArray<FUWCurrencyBalance>& OfferedCurrency, const TArray<FName>& RequestedItems,
	const TArray<FUWCurrencyBalance>& RequestedCurrency)
{
	// Validate offered items and currency
	for (const FUWCurrencyBalance& Currency : OfferedCurrency)
	{
		if (GetCurrencyBalance(Currency.CurrencyID) < Currency.Amount)
		{
			return false;
		}

		FUWCurrency CurrencyDef;
		if (!GetCurrencyDefinition(Currency.CurrencyID, CurrencyDef) || !CurrencyDef.bCanTrade)
		{
			return false;
		}
	}

	// Create offer
	FUWTradeOffer Offer;
	Offer.OfferID = FGuid::NewGuid().ToString();
	Offer.ReceiverID = ReceiverID;
	Offer.SenderItems = OfferedItems;
	Offer.SenderCurrency = OfferedCurrency;
	Offer.ReceiverItems = RequestedItems;
	Offer.ReceiverCurrency = RequestedCurrency;
	Offer.Status = EUWTransactionStatus::Pending;
	Offer.CreatedAt = FDateTime::Now();
	Offer.ExpiresAt = FDateTime::Now() + FTimespan::FromMinutes(5);

	// Store locally (server integration would forward this to the receiver)
	PendingTradeOffers.Add(Offer);
	OnTradeOfferReceived.Broadcast(Offer);

	return true;
}

bool UUWEconomySubsystem::AcceptTradeOffer(const FString& OfferID)
{
	// Find the offer
	int32 OfferIndex = -1;
	for (int32 i = 0; i < PendingTradeOffers.Num(); i++)
	{
		if (PendingTradeOffers[i].OfferID == OfferID)
		{
			OfferIndex = i;
			break;
		}
	}

	if (OfferIndex < 0)
	{
		return false;
	}

	FUWTradeOffer& Offer = PendingTradeOffers[OfferIndex];

	// Check expiration
	if (FDateTime::Now() > Offer.ExpiresAt)
	{
		PendingTradeOffers.RemoveAt(OfferIndex);
		return false;
	}

	// [C2/H5] Skip pre-validation with GetCurrencyBalance — it creates a TOCTOU window.
	// RemoveCurrency atomically checks and deducts, so we rely on it directly.

	// Deduct sender's offered currency BEFORE granting to receiver
	for (const FUWCurrencyBalance& Currency : Offer.SenderCurrency)
	{
		if (!RemoveCurrency(Currency.CurrencyID, Currency.Amount, EUWTransactionType::Transfer))
		{
			// Rollback any sender deductions already made
			for (const FUWCurrencyBalance& RollbackCurrency : Offer.SenderCurrency)
			{
				if (&RollbackCurrency == &Currency)
				{
					break; // Stop at the one that failed
				}
				AddCurrency(RollbackCurrency.CurrencyID, RollbackCurrency.Amount, EUWTransactionType::Transfer);
			}
			return false;
		}
	}

	// Deduct receiver's currency
	for (int32 i = 0; i < Offer.ReceiverCurrency.Num(); i++)
	{
		const FUWCurrencyBalance& Currency = Offer.ReceiverCurrency[i];
		if (!RemoveCurrency(Currency.CurrencyID, Currency.Amount, EUWTransactionType::Transfer))
		{
			// Rollback receiver deductions
			for (int32 j = 0; j < i; j++)
			{
				AddCurrency(Offer.ReceiverCurrency[j].CurrencyID, Offer.ReceiverCurrency[j].Amount, EUWTransactionType::Transfer);
			}
			// Rollback all sender deductions
			for (const FUWCurrencyBalance& SenderCurrency : Offer.SenderCurrency)
			{
				AddCurrency(SenderCurrency.CurrencyID, SenderCurrency.Amount, EUWTransactionType::Transfer);
			}
			return false;
		}
	}

	// Grant sender's offered currency to receiver
	for (const FUWCurrencyBalance& Currency : Offer.SenderCurrency)
	{
		AddCurrency(Currency.CurrencyID, Currency.Amount, EUWTransactionType::Transfer);
	}

	// Grant receiver's offered currency to sender
	for (const FUWCurrencyBalance& Currency : Offer.ReceiverCurrency)
	{
		AddCurrency(Currency.CurrencyID, Currency.Amount, EUWTransactionType::Transfer);
	}

	// Grant sender's offered items to receiver
	if (UUWAvatarSubsystem* AvatarSubsystem = GetGameInstance()->GetSubsystem<UUWAvatarSubsystem>())
	{
		for (const FName& ItemID : Offer.SenderItems)
		{
			AvatarSubsystem->UnlockItem(ItemID);
		}
	}

	// Mark completed
	Offer.Status = EUWTransactionStatus::Completed;
	OnTradeCompleted.Broadcast(Offer);

	// Record transaction
	TArray<FUWCurrencyBalance> Changes;
	for (const FUWCurrencyBalance& Currency : Offer.SenderCurrency)
	{
		FUWCurrencyBalance Change;
		Change.CurrencyID = Currency.CurrencyID;
		Change.Amount = Currency.Amount;
		Changes.Add(Change);
	}
	RecordTransaction(EUWTransactionType::Transfer, Offer.OfferID, Changes);

	PendingTradeOffers.RemoveAt(OfferIndex);
	SaveData();

	return true;
}

bool UUWEconomySubsystem::DeclineTradeOffer(const FString& OfferID)
{
	for (int32 i = 0; i < PendingTradeOffers.Num(); i++)
	{
		if (PendingTradeOffers[i].OfferID == OfferID)
		{
			PendingTradeOffers.RemoveAt(i);
			return true;
		}
	}
	return false;
}

bool UUWEconomySubsystem::CancelTradeOffer(const FString& OfferID)
{
	return DeclineTradeOffer(OfferID);
}

FUWDailyReward UUWEconomySubsystem::GetCurrentDailyReward() const
{
	int32 Day = (DailyStreak % 7) + 1;
	for (const FUWDailyReward& Reward : DailyRewards)
	{
		if (Reward.Day == Day)
		{
			return Reward;
		}
	}
	return FUWDailyReward();
}

bool UUWEconomySubsystem::CanClaimDailyReward() const
{
	FDateTime Now = FDateTime::Now();
	FDateTime NextReset = LastDailyClaim + FTimespan::FromHours(24);
	return Now >= NextReset || LastDailyClaim == FDateTime();
}

bool UUWEconomySubsystem::ClaimDailyReward()
{
	if (!CanClaimDailyReward())
	{
		return false;
	}

	FDateTime Now = FDateTime::Now();

	// Check if streak should reset (missed more than 48 hours)
	if (LastDailyClaim != FDateTime() && (Now - LastDailyClaim).GetTotalHours() > 48)
	{
		DailyStreak = 0;
	}

	// Get the reward BEFORE incrementing streak, so Day 1 (streak=0 → day 1) is awarded correctly
	FUWDailyReward Reward = GetCurrentDailyReward();

	DailyStreak++;
	LastDailyClaim = Now;

	// Grant rewards
	for (const FUWCurrencyBalance& CurrencyReward : Reward.CurrencyRewards)
	{
		int64 Amount = FMath::RoundToInt64(CurrencyReward.Amount * Reward.BonusMultiplier);
		AddCurrency(CurrencyReward.CurrencyID, Amount, EUWTransactionType::DailyBonus);
	}

	// Grant items
	if (UUWAvatarSubsystem* AvatarSubsystem = GetGameInstance()->GetSubsystem<UUWAvatarSubsystem>())
	{
		for (const FName& ItemID : Reward.ItemRewards)
		{
			AvatarSubsystem->UnlockItem(ItemID);
		}
	}

	OnDailyRewardClaimed.Broadcast(Reward);
	SaveData();

	return true;
}

FTimespan UUWEconomySubsystem::GetTimeUntilDailyReset() const
{
	if (CanClaimDailyReward())
	{
		return FTimespan::Zero();
	}

	FDateTime NextReset = LastDailyClaim + FTimespan::FromHours(24);
	return NextReset - FDateTime::Now();
}

TArray<FUWGamePass> UUWEconomySubsystem::GetGamePassesForWorld(const FString& WorldID) const
{
	TArray<FUWGamePass> Result;
	for (const FUWGamePass& Pass : GamePasses)
	{
		if (Pass.WorldID == WorldID || Pass.WorldID.IsEmpty())
		{
			Result.Add(Pass);
		}
	}
	return Result;
}

bool UUWEconomySubsystem::PurchaseGamePass(const FString& PassID, FName PreferredCurrency)
{
	for (const FUWGamePass& Pass : GamePasses)
	{
		if (Pass.PassID == PassID)
		{
			// [C2] Atomic price selection + deduction: try each price atomically
			// via RemoveCurrency, eliminating TOCTOU race between check and deduct.
			const FUWPrice* SelectedPrice = nullptr;
			for (const FUWPrice& Price : Pass.Prices)
			{
				// [H4] Enforce daily spend limit
				if (!CheckDailySpendLimit(static_cast<float>(Price.Amount)))
				{
					continue;
				}

				// Atomic check-and-deduct
				if (RemoveCurrency(Price.CurrencyID, Price.Amount, EUWTransactionType::Purchase))
				{
					RecordDailySpend(static_cast<float>(Price.Amount));
					SelectedPrice = &Price;
					break;
				}
			}

			if (!SelectedPrice)
			{
				OnPurchaseFailed.Broadcast(TEXT("Insufficient funds"));
				return false;
			}

			OwnedGamePasses.Add(PassID);
			SaveData();
			return true;
		}
	}
	return false;
}

bool UUWEconomySubsystem::HasGamePass(const FString& PassID) const
{
	return OwnedGamePasses.Contains(PassID);
}

bool UUWEconomySubsystem::HasSubscriptionBenefit(FGameplayTag Benefit) const
{
	if (!IsSubscribed())
	{
		return false;
	}

	for (const FUWSubscriptionTier& Tier : SubscriptionTiers)
	{
		if (Tier.TierID == CurrentSubscription)
		{
			return Tier.Benefits.HasTag(Benefit);
		}
	}

	return false;
}

void UUWEconomySubsystem::InitializeCurrencies()
{
	// Soft currency (Coins)
	{
		FUWCurrency Currency;
		Currency.CurrencyID = FName("Coins");
		Currency.DisplayName = NSLOCTEXT("Economy", "Coins", "Coins");
		Currency.Type = EUWCurrencyType::Soft;
		Currency.Color = FLinearColor(1.0f, 0.84f, 0.0f);
		Currency.MaxAmount = 999999999;
		Currency.bCanTrade = true;
		Currencies.Add(Currency.CurrencyID, Currency);

		// Give starting balance
		FUWCurrencyBalance Balance;
		Balance.CurrencyID = Currency.CurrencyID;
		Balance.Amount = 1000;
		CurrencyBalances.Add(Balance);
	}

	// Premium currency (Gems)
	{
		FUWCurrency Currency;
		Currency.CurrencyID = FName("Gems");
		Currency.DisplayName = NSLOCTEXT("Economy", "Gems", "Gems");
		Currency.Type = EUWCurrencyType::Premium;
		Currency.Color = FLinearColor(0.3f, 0.8f, 1.0f);
		Currency.MaxAmount = 0;
		Currency.bCanTrade = false;
		Currencies.Add(Currency.CurrencyID, Currency);

		FUWCurrencyBalance Balance;
		Balance.CurrencyID = Currency.CurrencyID;
		Balance.Amount = 100;
		CurrencyBalances.Add(Balance);
	}
}

void UUWEconomySubsystem::InitializeShop()
{
	// Sample shop items
	{
		FUWShopItem Item;
		Item.ItemID = TEXT("shop_hoodie_premium");
		Item.DisplayName = NSLOCTEXT("Shop", "PremiumHoodie", "Premium Hoodie");
		Item.Description = NSLOCTEXT("Shop", "PremiumHoodieDesc", "A stylish hoodie with premium materials.");
		Item.Category = EUWShopCategory::Clothing;
		Item.GrantedItemID = FName("Top_Hoodie_Premium");
		Item.bIsFeatured = true;
		Item.bIsNew = true;

		FUWPrice Price;
		Price.CurrencyID = FName("Coins");
		Price.Amount = 500;
		Item.Prices.Add(Price);

		ShopItems.Add(Item);
	}

	{
		FUWShopItem Item;
		Item.ItemID = TEXT("shop_emote_wave");
		Item.DisplayName = NSLOCTEXT("Shop", "WaveEmote", "Wave Emote");
		Item.Description = NSLOCTEXT("Shop", "WaveEmoteDesc", "A friendly wave emote.");
		Item.Category = EUWShopCategory::Emotes;
		Item.GrantedItemID = FName("Emote_Wave");
		Item.bIsFeatured = true;

		FUWPrice Price;
		Price.CurrencyID = FName("Gems");
		Price.Amount = 50;
		Item.Prices.Add(Price);

		ShopItems.Add(Item);
	}
}

void UUWEconomySubsystem::InitializeDailyRewards()
{
	for (int32 Day = 1; Day <= 7; Day++)
	{
		FUWDailyReward Reward;
		Reward.Day = Day;
		Reward.BonusMultiplier = 1.0f + (Day - 1) * 0.1f;

		FUWCurrencyBalance CoinReward;
		CoinReward.CurrencyID = FName("Coins");
		CoinReward.Amount = 100 * Day;
		Reward.CurrencyRewards.Add(CoinReward);

		if (Day == 7)
		{
			FUWCurrencyBalance GemReward;
			GemReward.CurrencyID = FName("Gems");
			GemReward.Amount = 10;
			Reward.CurrencyRewards.Add(GemReward);
		}

		DailyRewards.Add(Reward);
	}
}

void UUWEconomySubsystem::InitializeSubscriptions()
{
	{
		FUWSubscriptionTier Tier;
		Tier.TierID = FName("Basic");
		Tier.DisplayName = NSLOCTEXT("Economy", "BasicSub", "Basic Subscription");
		Tier.MonthlyPriceCents = 499;
		Tier.MonthlyPremiumGrant = 500;
		SubscriptionTiers.Add(Tier);
	}

	{
		FUWSubscriptionTier Tier;
		Tier.TierID = FName("Premium");
		Tier.DisplayName = NSLOCTEXT("Economy", "PremiumSub", "Premium Subscription");
		Tier.MonthlyPriceCents = 999;
		Tier.MonthlyPremiumGrant = 1200;
		SubscriptionTiers.Add(Tier);
	}
}

void UUWEconomySubsystem::RecordTransaction(EUWTransactionType Type, const FString& ItemID, const TArray<FUWCurrencyBalance>& Changes)
{
	FUWTransaction Transaction;
	Transaction.TransactionID = FGuid::NewGuid().ToString();
	Transaction.Type = Type;
	Transaction.Status = EUWTransactionStatus::Completed;
	Transaction.ItemID = ItemID;
	Transaction.CurrencyChanges = Changes;
	Transaction.Timestamp = FDateTime::Now();

	TransactionHistory.Insert(Transaction, 0);

	// [M3] Keep history limited
	while (TransactionHistory.Num() > MaxTransactionHistory)
	{
		TransactionHistory.RemoveAt(TransactionHistory.Num() - 1);
	}
}

bool UUWEconomySubsystem::CheckDailySpendLimit(float Amount)
{
	const FDateTime Now = FDateTime::Now();

	// Reset counter if a new calendar day has started
	if (LastSpendResetDate.GetYear() != Now.GetYear()
		|| LastSpendResetDate.GetMonth() != Now.GetMonth()
		|| LastSpendResetDate.GetDay() != Now.GetDay())
	{
		TotalSpentToday = 0.0f;
		LastSpendResetDate = Now;
	}

	const float MaxDailySpend = UUWEconomySettings::Get()->MaxDailySpend;
	if (MaxDailySpend > 0.0f && (TotalSpentToday + Amount) > MaxDailySpend)
	{
		return false;
	}

	return true;
}

void UUWEconomySubsystem::RecordDailySpend(float Amount)
{
	TotalSpentToday += Amount;

	// Persist immediately so a process kill cannot reset the counter
	SaveData();
}

FUWCurrencyBalance* UUWEconomySubsystem::FindBalance(FName CurrencyID)
{
	for (FUWCurrencyBalance& Balance : CurrencyBalances)
	{
		if (Balance.CurrencyID == CurrencyID)
		{
			return &Balance;
		}
	}
	return nullptr;
}

const FUWCurrencyBalance* UUWEconomySubsystem::FindBalance(FName CurrencyID) const
{
	for (const FUWCurrencyBalance& Balance : CurrencyBalances)
	{
		if (Balance.CurrencyID == CurrencyID)
		{
			return &Balance;
		}
	}
	return nullptr;
}

void UUWEconomySubsystem::GrantItem(const FUWShopItem& Item)
{
	// Grant to appropriate subsystem based on item type
	if (UUWAvatarSubsystem* AvatarSubsystem = GetGameInstance()->GetSubsystem<UUWAvatarSubsystem>())
	{
		AvatarSubsystem->UnlockItem(Item.GrantedItemID);
	}
}

void UUWEconomySubsystem::LoadData()
{
	const FString SlotName = TEXT("UWEconomy");
	if (!UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		return;
	}

	UUWSaveGame* SaveGame = Cast<UUWSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	if (!SaveGame)
	{
		return;
	}

	FUWSavedEconomy& Data = SaveGame->Economy;

	// Migrate legacy parallel arrays if this is an old save that hasn't been migrated
	if (Data.CurrencyIDs.Num() > 0 && Data.Currencies.Num() == 0)
	{
		Data.MigrateLegacyArrays();
	}

	// Restore currency balances from structured entries
	for (const FUWSavedCurrencyEntry& Entry : Data.Currencies)
	{
		FUWCurrencyBalance* Balance = FindBalance(Entry.CurrencyID);
		if (Balance)
		{
			Balance->Amount = Entry.Amount;
			Balance->LifetimeEarned = Entry.LifetimeEarned;
			Balance->LifetimeSpent = Entry.LifetimeSpent;
		}
	}

	// Restore owned items
	OwnedItems.Empty();
	for (const FString& ItemID : Data.OwnedItems)
	{
		OwnedItems.Add(ItemID);
	}

	// Restore daily rewards
	DailyStreak = Data.DailyStreak;
	LastDailyClaim = Data.LastDailyClaim;

	// Restore game passes
	OwnedGamePasses = Data.OwnedGamePasses;

	// Restore subscription
	CurrentSubscription = Data.CurrentSubscription;
	SubscriptionExpires = Data.SubscriptionExpires;

	// Restore daily spend tracking
	TotalSpentToday = Data.TotalSpentToday;
	LastSpendResetDate = Data.CurrentSpendDate;

	// If the saved date is a different calendar day, reset the counter now
	const FDateTime Now = FDateTime::Now();
	if (LastSpendResetDate.GetYear() != Now.GetYear()
		|| LastSpendResetDate.GetMonth() != Now.GetMonth()
		|| LastSpendResetDate.GetDay() != Now.GetDay())
	{
		TotalSpentToday = 0.0f;
		LastSpendResetDate = Now;
	}

	// Check subscription expiration
	if (!CurrentSubscription.IsNone() && FDateTime::Now() > SubscriptionExpires)
	{
		CurrentSubscription = NAME_None;
	}
}

void UUWEconomySubsystem::SaveData()
{
	const FString SlotName = TEXT("UWEconomy");

	UUWSaveGame* SaveGame = Cast<UUWSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	if (!SaveGame)
	{
		SaveGame = Cast<UUWSaveGame>(UGameplayStatics::CreateSaveGameObject(UUWSaveGame::StaticClass()));
	}
	if (!SaveGame)
	{
		return;
	}

	FUWSavedEconomy& Data = SaveGame->Economy;

	// Save currency balances as structured entries
	Data.Currencies.Empty();
	Data.Currencies.Reserve(CurrencyBalances.Num());
	for (const FUWCurrencyBalance& Balance : CurrencyBalances)
	{
		FUWSavedCurrencyEntry Entry;
		Entry.CurrencyID = Balance.CurrencyID;
		Entry.Amount = Balance.Amount;
		Entry.LifetimeEarned = Balance.LifetimeEarned;
		Entry.LifetimeSpent = Balance.LifetimeSpent;
		Data.Currencies.Add(Entry);
	}

	// Clear any legacy data to keep save files clean
	Data.CurrencyIDs.Empty();
	Data.CurrencyAmounts.Empty();
	Data.CurrencyLifetimeEarned.Empty();
	Data.CurrencyLifetimeSpent.Empty();

	// Save owned items
	Data.OwnedItems = OwnedItems.Array();

	// Save daily rewards
	Data.DailyStreak = DailyStreak;
	Data.LastDailyClaim = LastDailyClaim;

	// Save game passes
	Data.OwnedGamePasses = OwnedGamePasses;

	// Save subscription
	Data.CurrentSubscription = CurrentSubscription;
	Data.SubscriptionExpires = SubscriptionExpires;

	// Save daily spend tracking (prevents restart bypass of daily limits)
	Data.TotalSpentToday = TotalSpentToday;
	Data.CurrentSpendDate = LastSpendResetDate;

	UGameplayStatics::SaveGameToSlot(SaveGame, SlotName, 0);
}

// ---------------------------------------------------------------------------
// Provider management
// ---------------------------------------------------------------------------

void UUWEconomySubsystem::SetEconomyProvider(TScriptInterface<IUWEconomyProvider> InProvider)
{
	EconomyProvider = InProvider;

	if (!InProvider.GetObject())
	{
		// Revert to built-in local fallback
		if (DefaultLocalProvider)
		{
			EconomyProvider.SetInterface(Cast<IUWEconomyProvider>(DefaultLocalProvider));
			EconomyProvider.SetObject(DefaultLocalProvider);
		}
		EconomyMode = EUWEconomyMode::Local;
	}
	else if (InProvider.GetObject() == DefaultLocalProvider)
	{
		EconomyMode = EUWEconomyMode::Local;
	}
	else
	{
		// Determine mode from object type
		// If it's neither local nor explicitly networked, treat as custom
		EconomyMode = EUWEconomyMode::Custom;
	}
}

void UUWEconomySubsystem::SetEconomyMode(EUWEconomyMode NewMode)
{
	EconomyMode = NewMode;

	switch (NewMode)
	{
	case EUWEconomyMode::Local:
		{
			if (!DefaultLocalProvider)
			{
				DefaultLocalProvider = NewObject<UUWLocalEconomyProvider>(this);
			}
			EconomyProvider.SetInterface(Cast<IUWEconomyProvider>(DefaultLocalProvider));
			EconomyProvider.SetObject(DefaultLocalProvider);

			// Sync current subsystem state into local provider
			FString LocalPID = GetLocalPlayerID();
			for (const FUWCurrencyBalance& Balance : CurrencyBalances)
			{
				FGameplayTag Tag = FGameplayTag::RequestGameplayTag(Balance.CurrencyID, false);
				if (Tag.IsValid())
				{
					DefaultLocalProvider->SetBalance(LocalPID, Tag, static_cast<int32>(Balance.Amount));
				}
			}
		}
		break;

	case EUWEconomyMode::Networked:
		// Networked provider must be set externally via SetEconomyProvider
		// because it requires an actor component that the subsystem cannot own.
		// Log guidance if no provider is currently set or it's the local one.
		if (!EconomyProvider.GetObject() || EconomyProvider.GetObject() == DefaultLocalProvider)
		{
			UE_LOG(LogTemp, Warning,
				TEXT("UWEconomySubsystem::SetEconomyMode(Networked) — "
					 "call SetEconomyProvider() with a UWNetworkedEconomyProvider to complete setup. "
					 "Falling back to local provider until then."));
		}
		break;

	case EUWEconomyMode::Custom:
		// Custom provider must be supplied via SetEconomyProvider.
		if (!EconomyProvider.GetObject() || EconomyProvider.GetObject() == DefaultLocalProvider)
		{
			UE_LOG(LogTemp, Warning,
				TEXT("UWEconomySubsystem::SetEconomyMode(Custom) — "
					 "call SetEconomyProvider() with your provider to complete setup. "
					 "Falling back to local provider until then."));
		}
		break;
	}
}

FString UUWEconomySubsystem::GetLocalPlayerID() const
{
	UGameInstance* GI = GetGameInstance();
	if (!GI)
	{
		return TEXT("LocalPlayer_0");
	}

	UWorld* World = GI->GetWorld();
	if (!World)
	{
		return TEXT("LocalPlayer_0");
	}

	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC)
	{
		return TEXT("LocalPlayer_0");
	}

	// Try net ID first for multiplayer
	if (PC->PlayerState)
	{
		FUniqueNetIdRepl NetId = PC->PlayerState->GetUniqueId();
		if (NetId.IsValid())
		{
			return NetId->ToString();
		}
	}

	return TEXT("LocalPlayer_0");
}

// ---------------------------------------------------------------------------
// IUWModuleSaveable — central save pipeline integration
// ---------------------------------------------------------------------------

void UUWEconomySubsystem::WriteSaveData(FMemoryWriter& Ar)
{
	// Serialize currency balances
	int32 BalanceCount = CurrencyBalances.Num();
	Ar << BalanceCount;
	for (const FUWCurrencyBalance& Balance : CurrencyBalances)
	{
		FName ID = Balance.CurrencyID;
		int64 Amount = Balance.Amount;
		int64 Earned = Balance.LifetimeEarned;
		int64 Spent = Balance.LifetimeSpent;
		Ar << ID << Amount << Earned << Spent;
	}

	// Serialize owned items
	TArray<FString> OwnedItemsArray = OwnedItems.Array();
	Ar << OwnedItemsArray;

	// Serialize daily streak
	Ar << DailyStreak;
	Ar << LastDailyClaim;

	// Serialize game passes
	Ar << OwnedGamePasses;

	// Serialize subscription
	Ar << CurrentSubscription;
	Ar << SubscriptionExpires;

	// Serialize daily spend tracking (prevents restart bypass of daily limits)
	Ar << TotalSpentToday;
	Ar << LastSpendResetDate;
}

void UUWEconomySubsystem::ReadSaveData(FMemoryReader& Ar)
{
	// Deserialize currency balances
	int32 BalanceCount = 0;
	Ar << BalanceCount;
	for (int32 i = 0; i < BalanceCount; ++i)
	{
		FName ID;
		int64 Amount = 0;
		int64 Earned = 0;
		int64 Spent = 0;
		Ar << ID << Amount << Earned << Spent;

		FUWCurrencyBalance* Balance = FindBalance(ID);
		if (Balance)
		{
			Balance->Amount = Amount;
			Balance->LifetimeEarned = Earned;
			Balance->LifetimeSpent = Spent;
		}
	}

	// Deserialize owned items
	TArray<FString> OwnedItemsArray;
	Ar << OwnedItemsArray;
	OwnedItems.Empty();
	for (const FString& Item : OwnedItemsArray)
	{
		OwnedItems.Add(Item);
	}

	// Deserialize daily streak
	Ar << DailyStreak;
	Ar << LastDailyClaim;

	// Deserialize game passes
	Ar << OwnedGamePasses;

	// Deserialize subscription
	Ar << CurrentSubscription;
	Ar << SubscriptionExpires;

	// Deserialize daily spend tracking
	if (!Ar.AtEnd())
	{
		Ar << TotalSpentToday;
		Ar << LastSpendResetDate;

		// If the saved date is a different calendar day, reset the counter
		const FDateTime Now = FDateTime::Now();
		if (LastSpendResetDate.GetYear() != Now.GetYear()
			|| LastSpendResetDate.GetMonth() != Now.GetMonth()
			|| LastSpendResetDate.GetDay() != Now.GetDay())
		{
			TotalSpentToday = 0.0f;
			LastSpendResetDate = Now;
		}
	}
}
