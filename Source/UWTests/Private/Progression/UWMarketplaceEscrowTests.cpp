// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Marketplace/UWMarketplaceSubsystem.h"
#include "Marketplace/UWMarketplaceTypes.h"
#include "UObject/Package.h"
#include "Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace UWMarketplaceTest
{
	/** Build a baseline fixed-price listing. */
	static FUWMarketListing MakeListing(FName ItemID = TEXT("Sword"), int64 Price = 100, int32 Quantity = 1)
	{
		FUWMarketListing L;
		L.ItemID = ItemID;
		L.Price = Price;
		L.Quantity = Quantity;
		L.CurrencyID = TEXT("Gold");
		L.ListingType = EUWListingType::FixedPrice;
		return L;
	}
}

// =============================================================================
// 1. CreateListing rejects when EconomySubsystem is unavailable
//    (cannot validate ownership → phantom listing exploit blocked).
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWMarketplaceCreateListingNoEconomyTest,
	"UWTests.Progression.Marketplace.CreateListingNoEconomy",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWMarketplaceCreateListingNoEconomyTest::RunTest(const FString& Parameters)
{
	// Construct a standalone subsystem so the Initialize() bind to EconomySubsystem
	// never runs (no GameInstance). The internal pointer remains null.
	AddExpectedError(TEXT("EconomySubsystem"),
		EAutomationExpectedErrorFlags::Contains, /*Occurrences=*/ -1, /*bIsRegex=*/ false);

	UUWMarketplaceSubsystem* Sub = NewObject<UUWMarketplaceSubsystem>(UWTest::NewTestGameInstance());
	TestNotNull(TEXT("Subsystem"), Sub);

	FUWMarketListing L = UWMarketplaceTest::MakeListing();
	const FGuid ID = Sub->CreateListing(L);
	TestFalse(TEXT("CreateListing returns invalid GUID when economy unavailable"),
		ID.IsValid());

	return true;
}

// =============================================================================
// 2. CreateListing rejects invalid fields (no Price / no ItemID / bad Quantity)
//    BEFORE checking economy ownership — guards bad input early.
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWMarketplaceCreateListingInvalidFieldsTest,
	"UWTests.Progression.Marketplace.CreateListingInvalidFields",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWMarketplaceCreateListingInvalidFieldsTest::RunTest(const FString& Parameters)
{
	UUWMarketplaceSubsystem* Sub = NewObject<UUWMarketplaceSubsystem>(UWTest::NewTestGameInstance());

	// Missing ItemID
	{
		FUWMarketListing L = UWMarketplaceTest::MakeListing();
		L.ItemID = NAME_None;
		const FGuid ID = Sub->CreateListing(L);
		TestFalse(TEXT("No-ItemID rejected"), ID.IsValid());
	}
	// Zero Price
	{
		FUWMarketListing L = UWMarketplaceTest::MakeListing();
		L.Price = 0;
		const FGuid ID = Sub->CreateListing(L);
		TestFalse(TEXT("Zero-Price rejected"), ID.IsValid());
	}
	// Zero Quantity
	{
		FUWMarketListing L = UWMarketplaceTest::MakeListing();
		L.Quantity = 0;
		const FGuid ID = Sub->CreateListing(L);
		TestFalse(TEXT("Zero-Quantity rejected"), ID.IsValid());
	}
	// Missing CurrencyID
	{
		FUWMarketListing L = UWMarketplaceTest::MakeListing();
		L.CurrencyID = NAME_None;
		const FGuid ID = Sub->CreateListing(L);
		TestFalse(TEXT("No-CurrencyID rejected"), ID.IsValid());
	}

	return true;
}

// =============================================================================
// 3. BuyListing / CancelListing on unknown ListingID — defensive checks
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWMarketplaceUnknownListingTest,
	"UWTests.Progression.Marketplace.UnknownListing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWMarketplaceUnknownListingTest::RunTest(const FString& Parameters)
{
	UUWMarketplaceSubsystem* Sub = NewObject<UUWMarketplaceSubsystem>(UWTest::NewTestGameInstance());
	const FGuid Bogus = FGuid::NewGuid();
	FUniqueNetIdRepl Whoever;

	const bool bBought = Sub->BuyListing(Bogus, Whoever);
	TestFalse(TEXT("BuyListing on unknown ID returns false"), bBought);

	const bool bCancelled = Sub->CancelListing(Bogus, Whoever);
	TestFalse(TEXT("CancelListing on unknown ID returns false"), bCancelled);

	FUWMarketListing Out;
	TestFalse(TEXT("GetListing on unknown ID returns false"),
		Sub->GetListing(Bogus, Out));

	return true;
}

// =============================================================================
// 4. Fee calculation matches MarketplaceFeePercent
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWMarketplaceFeeCalculationTest,
	"UWTests.Progression.Marketplace.FeeCalculation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWMarketplaceFeeCalculationTest::RunTest(const FString& Parameters)
{
	UUWMarketplaceSubsystem* Sub = NewObject<UUWMarketplaceSubsystem>(UWTest::NewTestGameInstance());

	Sub->MarketplaceFeePercent = 5.0f;
	TestEqual(TEXT("5%% of 1000 = 50"), Sub->CalculateFee(1000), (int64)50);
	TestEqual(TEXT("5%% of 0 = 0"),     Sub->CalculateFee(0),    (int64)0);
	TestEqual(TEXT("5%% of 1 = 0"),     Sub->CalculateFee(1),    (int64)0);

	Sub->MarketplaceFeePercent = 10.0f;
	TestEqual(TEXT("10%% of 250 = 25"), Sub->CalculateFee(250), (int64)25);

	return true;
}

// =============================================================================
// 5. GetPlayerListings is empty before any sales — no phantom listings
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWMarketplaceEmptyPlayerListingsTest,
	"UWTests.Progression.Marketplace.EmptyPlayerListings",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWMarketplaceEmptyPlayerListingsTest::RunTest(const FString& Parameters)
{
	UUWMarketplaceSubsystem* Sub = NewObject<UUWMarketplaceSubsystem>(UWTest::NewTestGameInstance());
	FUniqueNetIdRepl Seller;

	const TArray<FUWMarketListing> Result = Sub->GetPlayerListings(Seller);
	TestEqual(TEXT("No listings for new player"), Result.Num(), 0);

	// Search should be empty too.
	FUWMarketSearchQuery Q;
	const FUWMarketSearchResult Search = Sub->SearchListings(Q);
	TestEqual(TEXT("Empty search result"), Search.Listings.Num(), 0);
	TestEqual(TEXT("TotalResults 0"), Search.TotalResults, 0);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
