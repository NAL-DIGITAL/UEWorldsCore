// Copyright NALWorlds Team. All Rights Reserved.

#include "Economy/UWEconomySubsystem.h"
#include "Avatar/UWAvatarSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Save/UWSaveGame.h"
#include "Progression/UWLevelingComponent.h"

void UUWEconomySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	InitializeCurrencies();
	InitializeShop();
	InitializeDailyRewards();
	InitializeSubscriptions();
	LoadData();
}

void UUWEconomySubsystem::Deinitialize()
{
	SaveData();
	Super::Deinitialize();
}

int64 UUWEconomySubsystem::GetCurrencyBalance(FName CurrencyID) const
{
	if (const FUWCurrencyBalance* Balance = FindBalance(CurrencyID))
	{
		return Balance->Amount;
	}
	return 0;
}

bool UUWEconomySubsystem::CanAfford(const TArray<FUWPrice>& Prices) const
{
	for (const FUWPrice& Price : Prices)
	{
		if (GetCurrencyBalance(Price.CurrencyID) >= Price.Amount)
		{
			return true;
		}
	}
	return Prices.Num() == 0;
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

	// Get currency definition
	FUWCurrency CurrencyDef;
	if (!GetCurrencyDefinition(CurrencyID, CurrencyDef))
	{
		return false;
	}

	// Find or create balance
	FUWCurrencyBalance* Balance = FindBalance(CurrencyID);
	if (!Balance)
	{
		FUWCurrencyBalance NewBalance;
		NewBalance.CurrencyID = CurrencyID;
		CurrencyBalances.Add(NewBalance);
		Balance = &CurrencyBalances.Last();
	}

	// Check max amount
	int64 NewAmount = Balance->Amount + Amount;
	if (CurrencyDef.MaxAmount > 0 && NewAmount > CurrencyDef.MaxAmount)
	{
		NewAmount = CurrencyDef.MaxAmount;
	}

	int64 ActualGain = NewAmount - Balance->Amount;
	Balance->Amount = NewAmount;
	Balance->LifetimeEarned += ActualGain;

	// Record transaction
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

	FUWCurrencyBalance* Balance = FindBalance(CurrencyID);
	if (!Balance || Balance->Amount < Amount)
	{
		return false;
	}

	Balance->Amount -= Amount;
	Balance->LifetimeSpent += Amount;

	// Record transaction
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

	// Find affordable price
	const FUWPrice* SelectedPrice = nullptr;
	for (const FUWPrice& Price : Item.Prices)
	{
		if (PreferredCurrency.IsNone() || Price.CurrencyID == PreferredCurrency)
		{
			if (CanAffordPrice(Price))
			{
				SelectedPrice = &Price;
				break;
			}
		}
	}

	if (!SelectedPrice && PreferredCurrency.IsNone())
	{
		// Try any currency
		for (const FUWPrice& Price : Item.Prices)
		{
			if (CanAffordPrice(Price))
			{
				SelectedPrice = &Price;
				break;
			}
		}
	}

	if (!SelectedPrice)
	{
		OnPurchaseFailed.Broadcast(TEXT("Insufficient funds"));
		return false;
	}

	// Process purchase
	if (!RemoveCurrency(SelectedPrice->CurrencyID, SelectedPrice->Amount, EUWTransactionType::Purchase))
	{
		OnPurchaseFailed.Broadcast(TEXT("Failed to deduct currency"));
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

	// Find affordable price
	const FUWPrice* SelectedPrice = nullptr;
	for (const FUWPrice& Price : Bundle.Prices)
	{
		if (PreferredCurrency.IsNone() || Price.CurrencyID == PreferredCurrency)
		{
			if (CanAffordPrice(Price))
			{
				SelectedPrice = &Price;
				break;
			}
		}
	}

	if (!SelectedPrice)
	{
		OnPurchaseFailed.Broadcast(TEXT("Insufficient funds"));
		return false;
	}

	// Process purchase
	if (!RemoveCurrency(SelectedPrice->CurrencyID, SelectedPrice->Amount, EUWTransactionType::Purchase))
	{
		OnPurchaseFailed.Broadcast(TEXT("Failed to deduct currency"));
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

	OnPurchaseCompleted.Broadcast(Transaction);
	SaveData();

	return true;
}

bool UUWEconomySubsystem::IsItemOwned(const FString& ItemID) const
{
	return OwnedItems.Contains(ItemID);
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

	// Verify the accepting player can pay their side (receiver currency)
	for (const FUWCurrencyBalance& Currency : Offer.ReceiverCurrency)
	{
		if (GetCurrencyBalance(Currency.CurrencyID) < Currency.Amount)
		{
			return false;
		}
	}

	// Execute the trade: deduct receiver's currency, grant sender's offered currency
	for (const FUWCurrencyBalance& Currency : Offer.ReceiverCurrency)
	{
		RemoveCurrency(Currency.CurrencyID, Currency.Amount, EUWTransactionType::Transfer);
	}
	for (const FUWCurrencyBalance& Currency : Offer.SenderCurrency)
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

	DailyStreak++;
	LastDailyClaim = Now;

	FUWDailyReward Reward = GetCurrentDailyReward();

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
			// Find affordable price
			const FUWPrice* SelectedPrice = nullptr;
			for (const FUWPrice& Price : Pass.Prices)
			{
				if (CanAffordPrice(Price))
				{
					SelectedPrice = &Price;
					break;
				}
			}

			if (!SelectedPrice)
			{
				return false;
			}

			if (!RemoveCurrency(SelectedPrice->CurrencyID, SelectedPrice->Amount, EUWTransactionType::Purchase))
			{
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

	// Keep history limited
	while (TransactionHistory.Num() > 1000)
	{
		TransactionHistory.RemoveAt(TransactionHistory.Num() - 1);
	}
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

	const FUWSavedEconomy& Data = SaveGame->Economy;

	// Restore currency balances
	int32 Count = FMath::Min(Data.CurrencyIDs.Num(), Data.CurrencyAmounts.Num());
	for (int32 i = 0; i < Count; i++)
	{
		FUWCurrencyBalance* Balance = FindBalance(Data.CurrencyIDs[i]);
		if (Balance)
		{
			Balance->Amount = Data.CurrencyAmounts[i];
			if (i < Data.CurrencyLifetimeEarned.Num())
			{
				Balance->LifetimeEarned = Data.CurrencyLifetimeEarned[i];
			}
			if (i < Data.CurrencyLifetimeSpent.Num())
			{
				Balance->LifetimeSpent = Data.CurrencyLifetimeSpent[i];
			}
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

	// Save currency balances
	Data.CurrencyIDs.Empty();
	Data.CurrencyAmounts.Empty();
	Data.CurrencyLifetimeEarned.Empty();
	Data.CurrencyLifetimeSpent.Empty();
	for (const FUWCurrencyBalance& Balance : CurrencyBalances)
	{
		Data.CurrencyIDs.Add(Balance.CurrencyID);
		Data.CurrencyAmounts.Add(Balance.Amount);
		Data.CurrencyLifetimeEarned.Add(Balance.LifetimeEarned);
		Data.CurrencyLifetimeSpent.Add(Balance.LifetimeSpent);
	}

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

	UGameplayStatics::SaveGameToSlot(SaveGame, SlotName, 0);
}
