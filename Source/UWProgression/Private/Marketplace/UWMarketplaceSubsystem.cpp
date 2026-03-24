// Copyright NALWorlds Team. All Rights Reserved.

#include "Marketplace/UWMarketplaceSubsystem.h"
#include "Economy/UWEconomySubsystem.h"
#include "Engine/GameInstance.h"
#include "TimerManager.h"

// ============================================================================
// Lifecycle
// ============================================================================

void UUWMarketplaceSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Depend on economy subsystem for currency operations
	Collection.InitializeDependency<UUWEconomySubsystem>();
	EconomySubsystem = GetGameInstance()->GetSubsystem<UUWEconomySubsystem>();

	// Start a repeating timer to check for expired listings every 60 seconds.
	// We use the GameInstance world's timer manager.
	if (UWorld* World = GetGameInstance()->GetWorld())
	{
		World->GetTimerManager().SetTimer(
			ExpirationTimerHandle,
			FTimerDelegate::CreateUObject(this, &UUWMarketplaceSubsystem::CheckExpiredListings),
			60.0f,
			/*bLoop=*/ true
		);
	}
}

void UUWMarketplaceSubsystem::Deinitialize()
{
	// Clear the expiration timer
	if (UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr)
	{
		World->GetTimerManager().ClearTimer(ExpirationTimerHandle);
	}

	Super::Deinitialize();
}

UUWMarketplaceSubsystem* UUWMarketplaceSubsystem::Get(const UGameInstance* GameInstance)
{
	if (GameInstance)
	{
		return GameInstance->GetSubsystem<UUWMarketplaceSubsystem>();
	}
	return nullptr;
}

// ============================================================================
// Listing Management
// ============================================================================

FGuid UUWMarketplaceSubsystem::CreateListing(FUWMarketListing& Listing)
{
	// Validate basic fields
	if (Listing.ItemID.IsNone() || Listing.Price <= 0 || Listing.Quantity <= 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: CreateListing failed — invalid ItemID, Price, or Quantity."));
		return FGuid();
	}

	if (Listing.CurrencyID.IsNone())
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: CreateListing failed — CurrencyID is required."));
		return FGuid();
	}

	// Assign deterministic fields
	Listing.ListingID = FGuid::NewGuid();
	Listing.CreatedAt = FDateTime::UtcNow();
	Listing.ExpiresAt = Listing.CreatedAt + FTimespan::FromSeconds(DefaultListingDuration);
	Listing.State = EUWListingState::Active;
	Listing.CurrentBid = 0;
	Listing.BidCount = 0;
	Listing.CurrentBidder = FUniqueNetIdRepl();

	// For auctions, initialize CurrentBid to the starting price so first bid must beat it
	if (Listing.ListingType == EUWListingType::Auction)
	{
		Listing.CurrentBid = Listing.Price;
	}

	ActiveListings.Add(Listing.ListingID, Listing);

	UE_LOG(LogTemp, Log, TEXT("UWMarketplace: Created listing %s for item '%s' (%s, %lld %s)"),
		*Listing.ListingID.ToString(),
		*Listing.ItemID.ToString(),
		Listing.ListingType == EUWListingType::FixedPrice ? TEXT("FixedPrice") : TEXT("Auction"),
		Listing.Price,
		*Listing.CurrencyID.ToString());

	OnListingCreated.Broadcast(Listing);

	return Listing.ListingID;
}

bool UUWMarketplaceSubsystem::CancelListing(const FGuid& ListingID, const FUniqueNetIdRepl& Requester)
{
	FUWMarketListing* Listing = FindListing(ListingID);
	if (!Listing)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: CancelListing — listing %s not found."), *ListingID.ToString());
		return false;
	}

	if (Listing->State != EUWListingState::Active)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: CancelListing — listing %s is not active (state=%d)."),
			*ListingID.ToString(), static_cast<int32>(Listing->State));
		return false;
	}

	// Only the seller can cancel
	if (!AreNetIdsEqual(Listing->SellerID, Requester))
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: CancelListing — requester is not the seller."));
		return false;
	}

	// If this is an auction with a current bidder, refund them
	if (Listing->ListingType == EUWListingType::Auction && Listing->BidCount > 0 && Listing->CurrentBidder.IsValid())
	{
		if (EconomySubsystem)
		{
			EconomySubsystem->AddCurrency(Listing->CurrencyID, Listing->CurrentBid, EUWTransactionType::Refund);
		}
		UE_LOG(LogTemp, Log, TEXT("UWMarketplace: Refunded %lld %s to bidder on cancelled auction %s."),
			Listing->CurrentBid, *Listing->CurrencyID.ToString(), *ListingID.ToString());
	}

	Listing->State = EUWListingState::Cancelled;

	UE_LOG(LogTemp, Log, TEXT("UWMarketplace: Listing %s cancelled."), *ListingID.ToString());
	OnListingCancelled.Broadcast(ListingID);

	return true;
}

bool UUWMarketplaceSubsystem::GetListing(const FGuid& ListingID, FUWMarketListing& OutListing) const
{
	const FUWMarketListing* Listing = FindListing(ListingID);
	if (Listing)
	{
		OutListing = *Listing;
		return true;
	}
	return false;
}

TArray<FUWMarketListing> UUWMarketplaceSubsystem::GetPlayerListings(const FUniqueNetIdRepl& SellerID) const
{
	TArray<FUWMarketListing> Result;
	for (const auto& Pair : ActiveListings)
	{
		if (AreNetIdsEqual(Pair.Value.SellerID, SellerID))
		{
			Result.Add(Pair.Value);
		}
	}
	return Result;
}

// ============================================================================
// Buying (Fixed-Price)
// ============================================================================

bool UUWMarketplaceSubsystem::BuyListing(const FGuid& ListingID, const FUniqueNetIdRepl& BuyerID)
{
	FUWMarketListing* Listing = FindListing(ListingID);
	if (!Listing)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: BuyListing — listing %s not found."), *ListingID.ToString());
		return false;
	}

	if (Listing->State != EUWListingState::Active)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: BuyListing — listing %s is not active."), *ListingID.ToString());
		return false;
	}

	if (Listing->ListingType != EUWListingType::FixedPrice)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: BuyListing — listing %s is an auction; use PlaceBid instead."), *ListingID.ToString());
		return false;
	}

	// Buyer must not be the seller
	if (AreNetIdsEqual(Listing->SellerID, BuyerID))
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: BuyListing — cannot buy your own listing."));
		return false;
	}

	if (!EconomySubsystem)
	{
		UE_LOG(LogTemp, Error, TEXT("UWMarketplace: BuyListing — EconomySubsystem is not available."));
		return false;
	}

	// Check buyer has enough funds
	const int64 TotalPrice = Listing->Price;
	if (EconomySubsystem->GetCurrencyBalance(Listing->CurrencyID) < TotalPrice)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: BuyListing — buyer cannot afford %lld %s."),
			TotalPrice, *Listing->CurrencyID.ToString());
		return false;
	}

	// Deduct from buyer
	if (!EconomySubsystem->RemoveCurrency(Listing->CurrencyID, TotalPrice, EUWTransactionType::Purchase))
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: BuyListing — failed to deduct currency from buyer."));
		return false;
	}

	// Calculate fee and seller payout
	const int64 Fee = CalculateFee(TotalPrice);
	const int64 SellerPayout = TotalPrice - Fee;

	// Credit seller (minus fee)
	EconomySubsystem->AddCurrency(Listing->CurrencyID, SellerPayout, EUWTransactionType::Sale);

	// Mark listing as sold
	Listing->State = EUWListingState::Sold;

	// Record in price history
	RecordSale(Listing->ItemID, TotalPrice, Listing->Quantity);

	UE_LOG(LogTemp, Log, TEXT("UWMarketplace: Listing %s sold. Price=%lld, Fee=%lld, SellerPayout=%lld."),
		*ListingID.ToString(), TotalPrice, Fee, SellerPayout);

	OnListingSold.Broadcast(*Listing, BuyerID);

	return true;
}

// ============================================================================
// Auction
// ============================================================================

bool UUWMarketplaceSubsystem::PlaceBid(const FGuid& ListingID, const FUniqueNetIdRepl& BidderID, int64 BidAmount)
{
	FUWMarketListing* Listing = FindListing(ListingID);
	if (!Listing)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: PlaceBid — listing %s not found."), *ListingID.ToString());
		return false;
	}

	if (Listing->State != EUWListingState::Active)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: PlaceBid — listing %s is not active."), *ListingID.ToString());
		return false;
	}

	if (Listing->ListingType != EUWListingType::Auction)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: PlaceBid — listing %s is not an auction."), *ListingID.ToString());
		return false;
	}

	// Check expiration
	if (FDateTime::UtcNow() >= Listing->ExpiresAt)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: PlaceBid — auction %s has expired."), *ListingID.ToString());
		return false;
	}

	// Bidder must not be the seller
	if (AreNetIdsEqual(Listing->SellerID, BidderID))
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: PlaceBid — seller cannot bid on own auction."));
		return false;
	}

	// Bid must exceed current bid + minimum increment
	const int64 MinRequired = Listing->CurrentBid + MinBidIncrement;
	if (BidAmount < MinRequired)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: PlaceBid — bid %lld is below minimum required %lld."),
			BidAmount, MinRequired);
		return false;
	}

	if (!EconomySubsystem)
	{
		UE_LOG(LogTemp, Error, TEXT("UWMarketplace: PlaceBid — EconomySubsystem is not available."));
		return false;
	}

	// Check that bidder can afford the bid
	if (EconomySubsystem->GetCurrencyBalance(Listing->CurrencyID) < BidAmount)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: PlaceBid — bidder cannot afford %lld %s."),
			BidAmount, *Listing->CurrencyID.ToString());
		return false;
	}

	// Deduct bid amount from new bidder (held in escrow)
	if (!EconomySubsystem->RemoveCurrency(Listing->CurrencyID, BidAmount, EUWTransactionType::Purchase))
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: PlaceBid — failed to deduct currency from bidder."));
		return false;
	}

	// Refund previous bidder if there was one
	if (Listing->BidCount > 0 && Listing->CurrentBidder.IsValid())
	{
		EconomySubsystem->AddCurrency(Listing->CurrencyID, Listing->CurrentBid, EUWTransactionType::Refund);
		UE_LOG(LogTemp, Log, TEXT("UWMarketplace: Refunded %lld %s to previous bidder on auction %s."),
			Listing->CurrentBid, *Listing->CurrencyID.ToString(), *ListingID.ToString());
	}

	// Update listing
	Listing->CurrentBid = BidAmount;
	Listing->CurrentBidder = BidderID;
	Listing->BidCount++;

	UE_LOG(LogTemp, Log, TEXT("UWMarketplace: Bid of %lld placed on auction %s (total bids: %d)."),
		BidAmount, *ListingID.ToString(), Listing->BidCount);

	OnBidPlaced.Broadcast(ListingID, BidderID, BidAmount);

	return true;
}

void UUWMarketplaceSubsystem::FinalizeAuction(const FGuid& ListingID)
{
	FUWMarketListing* Listing = FindListing(ListingID);
	if (!Listing)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: FinalizeAuction — listing %s not found."), *ListingID.ToString());
		return;
	}

	if (Listing->ListingType != EUWListingType::Auction)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMarketplace: FinalizeAuction — listing %s is not an auction."), *ListingID.ToString());
		return;
	}

	if (Listing->State != EUWListingState::Active)
	{
		// Already finalized, cancelled, or sold
		return;
	}

	const bool bHadBidder = Listing->BidCount > 0 && Listing->CurrentBidder.IsValid();

	if (bHadBidder)
	{
		// Auction won — transfer currency to seller (bidder's funds already held in escrow)
		const int64 Fee = CalculateFee(Listing->CurrentBid);
		const int64 SellerPayout = Listing->CurrentBid - Fee;

		if (EconomySubsystem)
		{
			EconomySubsystem->AddCurrency(Listing->CurrencyID, SellerPayout, EUWTransactionType::Sale);
		}

		Listing->State = EUWListingState::Sold;

		// Record in price history
		RecordSale(Listing->ItemID, Listing->CurrentBid, Listing->Quantity);

		UE_LOG(LogTemp, Log, TEXT("UWMarketplace: Auction %s finalized — sold for %lld (fee %lld, payout %lld)."),
			*ListingID.ToString(), Listing->CurrentBid, Fee, SellerPayout);

		OnListingSold.Broadcast(*Listing, Listing->CurrentBidder);
	}
	else
	{
		// No bidder — item returned to seller, listing expires
		Listing->State = EUWListingState::Expired;

		UE_LOG(LogTemp, Log, TEXT("UWMarketplace: Auction %s expired with no bids."), *ListingID.ToString());
		OnListingExpired.Broadcast(ListingID);
	}

	OnAuctionFinalized.Broadcast(ListingID, bHadBidder);
}

// ============================================================================
// Search
// ============================================================================

FUWMarketSearchResult UUWMarketplaceSubsystem::SearchListings(const FUWMarketSearchQuery& Query) const
{
	FUWMarketSearchResult Result;

	// Collect all matching listings
	TArray<FUWMarketListing> Matches;
	Matches.Reserve(ActiveListings.Num());

	for (const auto& Pair : ActiveListings)
	{
		const FUWMarketListing& Listing = Pair.Value;

		// Only active listings
		if (Listing.State != EUWListingState::Active)
		{
			continue;
		}

		// Filter: listing type
		if (Query.bFilterByListingType && Listing.ListingType != Query.ListingType)
		{
			continue;
		}

		// Filter: currency
		if (!Query.CurrencyID.IsNone() && Listing.CurrencyID != Query.CurrencyID)
		{
			continue;
		}

		// Filter: text search on item name
		if (!Query.SearchText.IsEmpty())
		{
			const FString ItemNameStr = Listing.ItemName.ToString();
			if (!ItemNameStr.Contains(Query.SearchText, ESearchCase::IgnoreCase))
			{
				continue;
			}
		}

		// Filter: tags (listing must have ALL of the filter tags)
		if (Query.FilterTags.Num() > 0 && !Listing.ItemTags.HasAll(Query.FilterTags))
		{
			continue;
		}

		// Filter: price range (use effective price — for auctions, that's CurrentBid)
		const int64 EffectivePrice = (Listing.ListingType == EUWListingType::Auction)
			? Listing.CurrentBid
			: Listing.Price;

		if (Query.MinPrice > 0 && EffectivePrice < Query.MinPrice)
		{
			continue;
		}
		if (Query.MaxPrice > 0 && EffectivePrice > Query.MaxPrice)
		{
			continue;
		}

		Matches.Add(Listing);
	}

	// Sort
	switch (Query.SortBy)
	{
	case EUWMarketSortBy::PriceAsc:
		Matches.Sort([](const FUWMarketListing& A, const FUWMarketListing& B)
		{
			const int64 PriceA = (A.ListingType == EUWListingType::Auction) ? A.CurrentBid : A.Price;
			const int64 PriceB = (B.ListingType == EUWListingType::Auction) ? B.CurrentBid : B.Price;
			return PriceA < PriceB;
		});
		break;

	case EUWMarketSortBy::PriceDesc:
		Matches.Sort([](const FUWMarketListing& A, const FUWMarketListing& B)
		{
			const int64 PriceA = (A.ListingType == EUWListingType::Auction) ? A.CurrentBid : A.Price;
			const int64 PriceB = (B.ListingType == EUWListingType::Auction) ? B.CurrentBid : B.Price;
			return PriceA > PriceB;
		});
		break;

	case EUWMarketSortBy::Newest:
		Matches.Sort([](const FUWMarketListing& A, const FUWMarketListing& B)
		{
			return A.CreatedAt > B.CreatedAt;
		});
		break;

	case EUWMarketSortBy::Ending:
		Matches.Sort([](const FUWMarketListing& A, const FUWMarketListing& B)
		{
			return A.ExpiresAt < B.ExpiresAt;
		});
		break;

	case EUWMarketSortBy::MostBids:
		Matches.Sort([](const FUWMarketListing& A, const FUWMarketListing& B)
		{
			return A.BidCount > B.BidCount;
		});
		break;
	}

	// Paginate
	Result.TotalResults = Matches.Num();
	Result.PageIndex = Query.PageIndex;

	const int32 StartIndex = Query.PageIndex * Query.PageSize;
	if (StartIndex < Matches.Num())
	{
		const int32 EndIndex = FMath::Min(StartIndex + Query.PageSize, Matches.Num());
		for (int32 i = StartIndex; i < EndIndex; ++i)
		{
			Result.Listings.Add(Matches[i]);
		}
	}

	return Result;
}

// ============================================================================
// Price History
// ============================================================================

TArray<FUWPriceHistoryEntry> UUWMarketplaceSubsystem::GetPriceHistory(FName ItemID, int32 MaxEntries) const
{
	const TArray<FUWPriceHistoryEntry>* History = PriceHistory.Find(ItemID);
	if (!History || History->Num() == 0)
	{
		return TArray<FUWPriceHistoryEntry>();
	}

	if (MaxEntries <= 0 || MaxEntries >= History->Num())
	{
		return *History;
	}

	// Return the most recent MaxEntries (history is stored newest-first)
	TArray<FUWPriceHistoryEntry> Result;
	Result.Reserve(MaxEntries);
	const int32 StartIndex = FMath::Max(0, History->Num() - MaxEntries);
	for (int32 i = History->Num() - 1; i >= StartIndex && Result.Num() < MaxEntries; --i)
	{
		Result.Add((*History)[i]);
	}
	return Result;
}

int64 UUWMarketplaceSubsystem::GetAveragePrice(FName ItemID, float TimeWindowHours) const
{
	const TArray<FUWPriceHistoryEntry>* History = PriceHistory.Find(ItemID);
	if (!History || History->Num() == 0)
	{
		return 0;
	}

	const FDateTime Cutoff = FDateTime::UtcNow() - FTimespan::FromHours(static_cast<double>(TimeWindowHours));

	int64 TotalPrice = 0;
	int32 Count = 0;

	for (const FUWPriceHistoryEntry& Entry : *History)
	{
		if (Entry.Timestamp >= Cutoff)
		{
			TotalPrice += Entry.Price * Entry.Quantity;
			Count += Entry.Quantity;
		}
	}

	if (Count == 0)
	{
		return 0;
	}

	return TotalPrice / Count;
}

void UUWMarketplaceSubsystem::RecordSale(FName ItemID, int64 Price, int32 Quantity)
{
	FUWPriceHistoryEntry Entry;
	Entry.ItemID = ItemID;
	Entry.Price = Price;
	Entry.Quantity = Quantity;
	Entry.Timestamp = FDateTime::UtcNow();

	TArray<FUWPriceHistoryEntry>& ItemHistory = PriceHistory.FindOrAdd(ItemID);
	ItemHistory.Add(Entry);

	// Cap history size — remove oldest entries
	while (ItemHistory.Num() > MaxPriceHistoryPerItem)
	{
		ItemHistory.RemoveAt(0);
	}
}

// ============================================================================
// Fees
// ============================================================================

int64 UUWMarketplaceSubsystem::CalculateFee(int64 Price) const
{
	if (Price <= 0 || MarketplaceFeePercent <= 0.0f)
	{
		return 0;
	}

	// Round up to ensure fee is at least 1 when percent > 0 and price > 0
	const double RawFee = static_cast<double>(Price) * static_cast<double>(MarketplaceFeePercent) / 100.0;
	return FMath::Max<int64>(1, static_cast<int64>(FMath::CeilToDouble(RawFee)));
}

// ============================================================================
// Expiration
// ============================================================================

void UUWMarketplaceSubsystem::CheckExpiredListings()
{
	const FDateTime Now = FDateTime::UtcNow();

	// Collect IDs to process (avoid modifying map while iterating)
	TArray<FGuid> ExpiredFixedPrice;
	TArray<FGuid> ExpiredAuctions;

	for (const auto& Pair : ActiveListings)
	{
		const FUWMarketListing& Listing = Pair.Value;
		if (Listing.State != EUWListingState::Active)
		{
			continue;
		}

		if (Now >= Listing.ExpiresAt)
		{
			if (Listing.ListingType == EUWListingType::Auction)
			{
				ExpiredAuctions.Add(Pair.Key);
			}
			else
			{
				ExpiredFixedPrice.Add(Pair.Key);
			}
		}
	}

	// Process expired fixed-price listings
	for (const FGuid& ID : ExpiredFixedPrice)
	{
		FUWMarketListing* Listing = FindListing(ID);
		if (Listing && Listing->State == EUWListingState::Active)
		{
			Listing->State = EUWListingState::Expired;
			UE_LOG(LogTemp, Log, TEXT("UWMarketplace: Fixed-price listing %s expired."), *ID.ToString());
			OnListingExpired.Broadcast(ID);
		}
	}

	// Finalize expired auctions (handles bidder payout or expiry)
	for (const FGuid& ID : ExpiredAuctions)
	{
		FinalizeAuction(ID);
	}
}

// ============================================================================
// Internal Helpers
// ============================================================================

FUWMarketListing* UUWMarketplaceSubsystem::FindListing(const FGuid& ListingID)
{
	return ActiveListings.Find(ListingID);
}

const FUWMarketListing* UUWMarketplaceSubsystem::FindListing(const FGuid& ListingID) const
{
	return ActiveListings.Find(ListingID);
}

bool UUWMarketplaceSubsystem::AreNetIdsEqual(const FUniqueNetIdRepl& A, const FUniqueNetIdRepl& B)
{
	if (!A.IsValid() || !B.IsValid())
	{
		return false;
	}
	return *A == *B;
}
