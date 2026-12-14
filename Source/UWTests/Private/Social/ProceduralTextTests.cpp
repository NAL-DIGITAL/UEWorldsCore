// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Text/UWProceduralText.h"
#include "Text/UWTextGrammar.h"

#if WITH_DEV_AUTOMATION_TESTS

// Helper: build a simple grammar rule map
static TMap<FName, TArray<FString>> MakeTestGrammar()
{
	TMap<FName, TArray<FString>> Rules;
	Rules.Add(FName(TEXT("origin")), { TEXT("Hello, #name#!") });
	Rules.Add(FName(TEXT("name")), { TEXT("traveler") });
	return Rules;
}

// ============================================================================
// Test: Basic expansion with rule substitution
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProceduralTextBasicExpansion,
	"UEWorlds.Social.ProceduralText.BasicExpansion",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FProceduralTextBasicExpansion::RunTest(const FString& Parameters)
{
	auto Rules = MakeTestGrammar();
	FString Result = UUWProceduralText::GenerateFromRules(Rules, FName(TEXT("origin")), 42);

	TestEqual(TEXT("Basic expansion"), Result, TEXT("Hello, traveler!"));

	return true;
}

// ============================================================================
// Test: Nested expansion
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProceduralTextNestedExpansion,
	"UEWorlds.Social.ProceduralText.NestedExpansion",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FProceduralTextNestedExpansion::RunTest(const FString& Parameters)
{
	TMap<FName, TArray<FString>> Rules;
	Rules.Add(FName(TEXT("origin")), { TEXT("#greeting# #title#") });
	Rules.Add(FName(TEXT("greeting")), { TEXT("Hello") });
	Rules.Add(FName(TEXT("title")), { TEXT("#adjective# warrior") });
	Rules.Add(FName(TEXT("adjective")), { TEXT("brave") });

	FString Result = UUWProceduralText::GenerateFromRules(Rules, FName(TEXT("origin")), 42);
	TestEqual(TEXT("Nested expansion"), Result, TEXT("Hello brave warrior"));

	return true;
}

// ============================================================================
// Test: Capitalize modifier
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProceduralTextCapitalize,
	"UEWorlds.Social.ProceduralText.CapitalizeModifier",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FProceduralTextCapitalize::RunTest(const FString& Parameters)
{
	TMap<FName, TArray<FString>> Rules;
	Rules.Add(FName(TEXT("origin")), { TEXT("#word.capitalize#") });
	Rules.Add(FName(TEXT("word")), { TEXT("hello") });

	FString Result = UUWProceduralText::GenerateFromRules(Rules, FName(TEXT("origin")), 42);
	TestEqual(TEXT("Capitalize modifier"), Result, TEXT("Hello"));

	return true;
}

// ============================================================================
// Test: Pluralization modifier
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProceduralTextPlural,
	"UEWorlds.Social.ProceduralText.PluralModifier",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FProceduralTextPlural::RunTest(const FString& Parameters)
{
	TMap<FName, TArray<FString>> Rules;
	Rules.Add(FName(TEXT("origin")), { TEXT("#item.s#") });
	Rules.Add(FName(TEXT("item")), { TEXT("sword") });

	FString Result = UUWProceduralText::GenerateFromRules(Rules, FName(TEXT("origin")), 42);
	TestEqual(TEXT("Plural modifier"), Result, TEXT("swords"));

	// Test -y pluralization
	TMap<FName, TArray<FString>> Rules2;
	Rules2.Add(FName(TEXT("origin")), { TEXT("#item.s#") });
	Rules2.Add(FName(TEXT("item")), { TEXT("berry") });

	FString Result2 = UUWProceduralText::GenerateFromRules(Rules2, FName(TEXT("origin")), 42);
	TestEqual(TEXT("Y-plural modifier"), Result2, TEXT("berries"));

	return true;
}

// ============================================================================
// Test: Article (a/an) modifier
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProceduralTextArticle,
	"UEWorlds.Social.ProceduralText.ArticleModifier",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FProceduralTextArticle::RunTest(const FString& Parameters)
{
	TMap<FName, TArray<FString>> Rules;
	Rules.Add(FName(TEXT("origin")), { TEXT("#item.a#") });
	Rules.Add(FName(TEXT("item")), { TEXT("sword") });

	FString Result = UUWProceduralText::GenerateFromRules(Rules, FName(TEXT("origin")), 42);
	TestEqual(TEXT("Article 'a'"), Result, TEXT("a sword"));

	TMap<FName, TArray<FString>> Rules2;
	Rules2.Add(FName(TEXT("origin")), { TEXT("#item.a#") });
	Rules2.Add(FName(TEXT("item")), { TEXT("axe") });

	FString Result2 = UUWProceduralText::GenerateFromRules(Rules2, FName(TEXT("origin")), 42);
	TestEqual(TEXT("Article 'an'"), Result2, TEXT("an axe"));

	return true;
}

// ============================================================================
// Test: Missing rule returns empty
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProceduralTextMissingRule,
	"UEWorlds.Social.ProceduralText.MissingRuleEmpty",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FProceduralTextMissingRule::RunTest(const FString& Parameters)
{
	TMap<FName, TArray<FString>> Rules;
	Rules.Add(FName(TEXT("origin")), { TEXT("Hello") });

	FString Result = UUWProceduralText::GenerateFromRules(Rules, FName(TEXT("nonexistent")), 42);
	TestTrue(TEXT("Missing rule returns empty"), Result.IsEmpty());

	return true;
}

// ============================================================================
// Test: Null grammar returns empty
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProceduralTextNullGrammar,
	"UEWorlds.Social.ProceduralText.NullGrammarSafe",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FProceduralTextNullGrammar::RunTest(const FString& Parameters)
{
	FString Result = UUWTextGrammar::GenerateFrom(nullptr, FName(TEXT("origin")));
	TestTrue(TEXT("Null grammar returns empty"), Result.IsEmpty());

	return true;
}

// ============================================================================
// Test: DataAsset-based generation
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProceduralTextDataAsset,
	"UEWorlds.Social.ProceduralText.DataAssetGeneration",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FProceduralTextDataAsset::RunTest(const FString& Parameters)
{
	auto* Grammar = NewObject<UUWTextGrammar>();

	FUWStringArray OriginArr;
	OriginArr.Values.Add(TEXT("The #item#"));
	Grammar->Rules.Add(FName(TEXT("origin")), OriginArr);

	FUWStringArray ItemArr;
	ItemArr.Values.Add(TEXT("crystal"));
	Grammar->Rules.Add(FName(TEXT("item")), ItemArr);

	FString Result = UUWTextGrammar::GenerateFrom(Grammar, FName(TEXT("origin")), 42);
	TestEqual(TEXT("DataAsset generation"), Result, TEXT("The crystal"));

	return true;
}

// ============================================================================
// Test: Deterministic output with same seed
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProceduralTextDeterministic,
	"UEWorlds.Social.ProceduralText.DeterministicSeed",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FProceduralTextDeterministic::RunTest(const FString& Parameters)
{
	TMap<FName, TArray<FString>> Rules;
	Rules.Add(FName(TEXT("origin")), { TEXT("#color# #item#") });
	Rules.Add(FName(TEXT("color")), { TEXT("red"), TEXT("blue"), TEXT("green") });
	Rules.Add(FName(TEXT("item")), { TEXT("sword"), TEXT("shield"), TEXT("helm") });

	FString Result1 = UUWProceduralText::GenerateFromRules(Rules, FName(TEXT("origin")), 12345);
	FString Result2 = UUWProceduralText::GenerateFromRules(Rules, FName(TEXT("origin")), 12345);

	TestEqual(TEXT("Same seed = same output"), Result1, Result2);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
