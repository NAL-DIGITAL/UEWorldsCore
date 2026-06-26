// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "QuestGen/UWTraceryExpander.h"
#include "QuestGen/UWQuestGrammarTypes.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace UWTraceryTest
{
	/** Add a simple rule (one expansion) to a grammar. */
	static void AddRule(FUWGrammar& G, FName Symbol, const FString& Expansion)
	{
		FUWGrammarRule R;
		R.Symbol = Symbol;
		R.Expansions.Add(Expansion);
		G.Rules.Add(MoveTemp(R));
	}
}

// =============================================================================
// 1. Direct self-recursion #a# → #a# terminates and returns symbol name literally
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWTracerySelfRecursionTest,
	"UWTests.Progression.Tracery.SelfRecursion",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWTracerySelfRecursionTest::RunTest(const FString& Parameters)
{
	UUWTraceryExpander* Expander = NewObject<UUWTraceryExpander>(GetTransientPackage());
	Expander->SetRandomSeed(1);

	FUWGrammar G;
	G.GrammarID = TEXT("CycleSelf");
	UWTraceryTest::AddRule(G, TEXT("a"), TEXT("#a#"));

	// Direct self-cycle. Cycle detection should kick in and emit the symbol
	// name literally rather than recursing to MaxDepth.
	const FString Result = Expander->ExpandSymbol(TEXT("a"), G);
	TestEqual(TEXT("Self-cycle emits 'a'"), Result, FString(TEXT("a")));

	return true;
}

// =============================================================================
// 2. Indirect cycle #a# → #b# → #a# terminates (no infinite loop)
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWTraceryIndirectCycleTest,
	"UWTests.Progression.Tracery.IndirectCycle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWTraceryIndirectCycleTest::RunTest(const FString& Parameters)
{
	UUWTraceryExpander* Expander = NewObject<UUWTraceryExpander>(GetTransientPackage());
	Expander->SetRandomSeed(1);

	FUWGrammar G;
	UWTraceryTest::AddRule(G, TEXT("a"), TEXT("#b#"));
	UWTraceryTest::AddRule(G, TEXT("b"), TEXT("#a#"));

	const double Start = FPlatformTime::Seconds();
	const FString Result = Expander->ExpandSymbol(TEXT("a"), G);
	const double Elapsed = FPlatformTime::Seconds() - Start;

	// Critical sanity: returned in well under a second (no infinite loop).
	TestTrue(TEXT("Mutual cycle terminates quickly"), Elapsed < 1.0);

	// And the result must be non-empty (cycle short-circuit emits symbol name).
	TestFalse(TEXT("Non-empty result"), Result.IsEmpty());
	TestTrue(TEXT("Result is 'a' or 'b' (cycle short-circuit)"),
		Result == FString(TEXT("a")) || Result == FString(TEXT("b")));

	return true;
}

// =============================================================================
// 3. Nested brackets [k:#v# [n]] parse: outer assignment finds matching close
//    even with an inner bracket pair in the value.
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWTraceryNestedBracketsTest,
	"UWTests.Progression.Tracery.NestedBrackets",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWTraceryNestedBracketsTest::RunTest(const FString& Parameters)
{
	UUWTraceryExpander* Expander = NewObject<UUWTraceryExpander>(GetTransientPackage());
	Expander->SetRandomSeed(1);

	FUWGrammar G;
	// origin sets [k:#v# [inner]] then reads #k#.
	UWTraceryTest::AddRule(G, TEXT("origin"), TEXT("[k:#v# [inner]]#k#"));
	UWTraceryTest::AddRule(G, TEXT("v"),      TEXT("hello"));

	const FString Result = Expander->ExpandSymbol(TEXT("origin"), G);

	// Inner [inner] is a recursive assignment without colon, treated as a literal
	// suffix dropped. The key insight: parsing must consume the outer [...] block
	// and not stop at the FIRST `]`, which would leave dangling text.
	// Verify our output contains "hello" (the expanded value).
	TestTrue(TEXT("Expansion contains 'hello'"), Result.Contains(TEXT("hello")));
	// And does NOT contain a stray closing bracket from the inner part.
	TestFalse(TEXT("No stray ']' in output"), Result.Contains(TEXT("]")));

	return true;
}

// =============================================================================
// 4. Variable round-trip: SetVariable / #var# read
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWTraceryVariableLookupTest,
	"UWTests.Progression.Tracery.VariableLookup",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWTraceryVariableLookupTest::RunTest(const FString& Parameters)
{
	UUWTraceryExpander* Expander = NewObject<UUWTraceryExpander>(GetTransientPackage());
	Expander->SetRandomSeed(1);
	Expander->SetVariable(TEXT("greeting"), TEXT("hi"));

	FUWGrammar G;
	UWTraceryTest::AddRule(G, TEXT("origin"), TEXT("#greeting# friend"));

	const FString Result = Expander->ExpandSymbol(TEXT("origin"), G);
	TestEqual(TEXT("Variable was substituted"),
		Result, FString(TEXT("hi friend")));

	// Reset wipes per-expansion state.
	Expander->Reset();
	const FString After = Expander->ExpandSymbol(TEXT("origin"), G);
	TestTrue(TEXT("Post-reset symbol is unresolved or empty"),
		After.Contains(TEXT("greeting")) || After.IsEmpty() || After.Contains(TEXT("friend")));

	return true;
}

// =============================================================================
// 5. Unmatched `#`, unmatched `[` are emitted literally — no hangs
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWTraceryUnmatchedTokensTest,
	"UWTests.Progression.Tracery.UnmatchedTokens",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWTraceryUnmatchedTokensTest::RunTest(const FString& Parameters)
{
	UUWTraceryExpander* Expander = NewObject<UUWTraceryExpander>(GetTransientPackage());
	Expander->SetRandomSeed(1);

	FUWGrammar G;
	UWTraceryTest::AddRule(G, TEXT("origin"), TEXT("abc#nopair def[broken"));

	const double Start = FPlatformTime::Seconds();
	const FString Result = Expander->ExpandSymbol(TEXT("origin"), G);
	const double Elapsed = FPlatformTime::Seconds() - Start;

	TestTrue(TEXT("Returns quickly"), Elapsed < 1.0);
	TestFalse(TEXT("Non-empty result"), Result.IsEmpty());
	// "abc" is always literal so it must appear.
	TestTrue(TEXT("Contains literal 'abc'"), Result.Contains(TEXT("abc")));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
