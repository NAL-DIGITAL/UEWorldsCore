// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWEconomyTypes.generated.h"

// Currency type
UENUM(BlueprintType)
enum class EUWCurrencyType : uint8
{
	Soft,       // Earned in-game (coins, credits)
	Premium,    // Purchased with real money (gems, crystals)
	Event,      // Limited-time event currency
	Seasonal,   // Seasonal currency
	Creator     // Creator revenue currency
};

// Transaction type
UENUM(BlueprintType)
enum class EUWTransactionType : uint8
{
	Purchase,       // Bought from shop
	Sale,           // Sold to shop
	Reward,         // Quest/achievement reward
	Gift,           // Gifted from another player
	Transfer,       // Player-to-player transfer
	Subscription,   // Premium subscription
	CreatorPayout,  // Creator earnings
	Refund,         // Refund from purchase
	AdminGrant,     // Admin/system grant
	EventReward,    // Event reward
	DailyBonus,     // Daily login bonus
	LevelUp         // Level up reward
};

// Transaction status
UENUM(BlueprintType)
enum class EUWTransactionStatus : uint8
{
	Pending,
	Completed,
	Failed,
	Refunded,
	Cancelled
};

// Shop category
UENUM(BlueprintType)
enum class EUWShopCategory : uint8
{
	Featured,
	Avatar,
	Clothing,
	Accessories,
	Emotes,
	Effects,
	Worlds,
	GamePasses,
	Bundles,
	Seasonal,
	Limited
};

// Currency definition
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWCurrency
{
	GENERATED_BODY()

	// Currency ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FName CurrencyID;

	// Display name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FText DisplayName;

	// Currency type
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	EUWCurrencyType Type = EUWCurrencyType::Soft;

	// Icon
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	TSoftObjectPtr<UTexture2D> Icon;

	// Color
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FLinearColor Color = FLinearColor::Yellow;

	// Max amount a player can hold (0 = unlimited)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	int64 MaxAmount = 0;

	// Can be traded between players
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	bool bCanTrade = false;

	// Exchange rate to premium currency (0 = not exchangeable)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	float ExchangeRate = 0.0f;
};

// Player's currency balance
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWCurrencyBalance
{
	GENERATED_BODY()

	// Currency ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FName CurrencyID;

	// Current amount
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	int64 Amount = 0;

	// Lifetime earned
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	int64 LifetimeEarned = 0;

	// Lifetime spent
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	int64 LifetimeSpent = 0;
};

// Price (can be multiple currencies)
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWPrice
{
	GENERATED_BODY()

	// Currency ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FName CurrencyID;

	// Amount
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	int64 Amount = 0;

	// Original price (for showing discounts)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	int64 OriginalAmount = 0;

	// Is on sale
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	bool bOnSale = false;
};

// Shop item
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWShopItem
{
	GENERATED_BODY()

	// Item ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FString ItemID;

	// Display name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FText DisplayName;

	// Description
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FText Description;

	// Category
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	EUWShopCategory Category = EUWShopCategory::Avatar;

	// Thumbnail
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	TSoftObjectPtr<UTexture2D> Thumbnail;

	// Prices (can have multiple currency options)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	TArray<FUWPrice> Prices;

	// Granted item ID (avatar item, emote, etc.)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FName GrantedItemID;

	// Granted item type (for proper handling)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FGameplayTag GrantedItemType;

	// Is this a limited item
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	bool bIsLimited = false;

	// Stock remaining (-1 = unlimited)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	int32 StockRemaining = -1;

	// Sale end time (for limited sales)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FDateTime SaleEndTime;

	// Required level to purchase
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	int32 RequiredLevel = 0;

	// Tags for filtering
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FGameplayTagContainer Tags;

	// Is featured
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	bool bIsFeatured = false;

	// Is new
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	bool bIsNew = false;

	// Creator ID (if UGC item)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FString CreatorID;

	// Creator revenue share (0-1)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	float CreatorRevenue = 0.0f;
};

// Bundle definition
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWShopBundle
{
	GENERATED_BODY()

	// Bundle ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FString BundleID;

	// Display name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FText DisplayName;

	// Description
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FText Description;

	// Thumbnail
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	TSoftObjectPtr<UTexture2D> Thumbnail;

	// Items in bundle
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	TArray<FString> ItemIDs;

	// Bundle price
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	TArray<FUWPrice> Prices;

	// Individual items total price (for showing savings)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	int64 IndividualTotal = 0;

	// Sale end time
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FDateTime SaleEndTime;
};

// Transaction record
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWTransaction
{
	GENERATED_BODY()

	// Transaction ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FString TransactionID;

	// Transaction type
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	EUWTransactionType Type = EUWTransactionType::Purchase;

	// Status
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	EUWTransactionStatus Status = EUWTransactionStatus::Pending;

	// Currency changes (can be multiple)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	TArray<FUWCurrencyBalance> CurrencyChanges;

	// Item ID involved (if applicable)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FString ItemID;

	// Other player ID (for trades/gifts)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FString OtherPlayerID;

	// Timestamp
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FDateTime Timestamp;

	// Description
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FText Description;

	FUWTransaction() : Timestamp(FDateTime::Now()) {}
};

// Daily reward
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWDailyReward
{
	GENERATED_BODY()

	// Day number (1-7, then repeats)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	int32 Day = 1;

	// Currency rewards
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	TArray<FUWCurrencyBalance> CurrencyRewards;

	// Item rewards
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	TArray<FName> ItemRewards;

	// Bonus multiplier (for consecutive days)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	float BonusMultiplier = 1.0f;
};

// Trade offer
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWTradeOffer
{
	GENERATED_BODY()

	// Offer ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FString OfferID;

	// Sender player ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FString SenderID;

	// Receiver player ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FString ReceiverID;

	// Sender offers
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	TArray<FName> SenderItems;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	TArray<FUWCurrencyBalance> SenderCurrency;

	// Receiver offers
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	TArray<FName> ReceiverItems;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	TArray<FUWCurrencyBalance> ReceiverCurrency;

	// Status
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	EUWTransactionStatus Status = EUWTransactionStatus::Pending;

	// Expiration
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FDateTime ExpiresAt;

	// Created
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FDateTime CreatedAt;

	FUWTradeOffer() : ExpiresAt(FDateTime::Now() + FTimespan::FromMinutes(5)), CreatedAt(FDateTime::Now()) {}
};

// Game pass
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWGamePass
{
	GENERATED_BODY()

	// Pass ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FString PassID;

	// Display name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FText DisplayName;

	// Description
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FText Description;

	// World this pass is for
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FString WorldID;

	// Price
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	TArray<FUWPrice> Prices;

	// Benefits granted
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FGameplayTagContainer GrantedTags;

	// Thumbnail
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	TSoftObjectPtr<UTexture2D> Thumbnail;
};

// Subscription tier
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWSubscriptionTier
{
	GENERATED_BODY()

	// Tier ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FName TierID;

	// Display name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FText DisplayName;

	// Monthly price (real currency in cents)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	int32 MonthlyPriceCents = 0;

	// Monthly premium currency grant
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	int64 MonthlyPremiumGrant = 0;

	// Benefits
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	FGameplayTagContainer Benefits;

	// Exclusive items
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	TArray<FName> ExclusiveItems;
};
