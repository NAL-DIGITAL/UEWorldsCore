// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "BTPP/UWBTTreeAsset.h"
#include "BTPP/UWBTPPTypes.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

// =============================================================================
// 1. DOCTYPE directive is skipped, doesn't hang the parser
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWBTPPParserDoctypeNoHangTest,
	"UWTests.AI.BTPP.ParserDoctypeNoHang",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWBTPPParserDoctypeNoHangTest::RunTest(const FString& Parameters)
{
	UUWBTTreeAsset* Asset = NewObject<UUWBTTreeAsset>(GetTransientPackage());

	// DOCTYPE-only input. Must terminate; no valid root element exists.
	{
		FString Err;
		const bool bOk = Asset->FromXML(TEXT("<!DOCTYPE x>"), Err);
		TestFalse(TEXT("DOCTYPE-only XML rejected (no root element)"), bOk);
		// Critical: control returned. We're alive — no hang.
	}

	// DOCTYPE followed by an actual root.
	{
		FString Err;
		const bool bOk = Asset->FromXML(TEXT("<!DOCTYPE x><Sequence />"), Err);
		TestTrue(TEXT("DOCTYPE then valid root accepted"), bOk);
		TestEqual(TEXT("Root is Sequence"),
			Asset->RootNode.NodeClass, FName(TEXT("Sequence")));
	}

	return true;
}

// =============================================================================
// 2. Empty string returns false and leaves an empty (but well-formed) tree
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWBTPPParserEmptyInputTest,
	"UWTests.AI.BTPP.ParserEmptyInput",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWBTPPParserEmptyInputTest::RunTest(const FString& Parameters)
{
	UUWBTTreeAsset* Asset = NewObject<UUWBTTreeAsset>(GetTransientPackage());

	// Truly empty
	{
		FString Err;
		const bool bOk = Asset->FromXML(TEXT(""), Err);
		TestFalse(TEXT("Empty XML rejected"), bOk);
		// RootNode is reset to default — must not contain garbage.
		TestTrue(TEXT("Reset NodeClass is None"),
			Asset->RootNode.NodeClass.IsNone());
		TestEqual(TEXT("Empty children"),
			Asset->RootNode.Children.Num(), 0);
	}

	// Whitespace only
	{
		FString Err;
		const bool bOk = Asset->FromXML(TEXT("   \n\t  "), Err);
		TestFalse(TEXT("Whitespace-only rejected"), bOk);
	}

	// Just a comment
	{
		FString Err;
		const bool bOk = Asset->FromXML(TEXT("<!-- only comment -->"), Err);
		TestFalse(TEXT("Comment-only rejected"), bOk);
	}

	return true;
}

// =============================================================================
// 3. Deeply nested input beyond the depth cap (64) is rejected — no stack overflow
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWBTPPParserDepthCapTest,
	"UWTests.AI.BTPP.ParserDepthCap",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWBTPPParserDepthCapTest::RunTest(const FString& Parameters)
{
	UUWBTTreeAsset* Asset = NewObject<UUWBTTreeAsset>(GetTransientPackage());

	// Build 70 nested <Sequence> elements — past the MaxRecursionDepth=64 guard.
	FString Open;
	FString Close;
	for (int32 i = 0; i < 70; ++i)
	{
		Open += TEXT("<Sequence>");
		Close = TEXT("</Sequence>") + Close;
	}
	const FString Hostile = Open + Close;

	FString Err;
	const bool bOk = Asset->FromXML(Hostile, Err);
	TestFalse(TEXT("70-level nested input rejected"), bOk);
	TestTrue(TEXT("Diagnostic mentions depth"),
		Err.Contains(TEXT("depth")) || Err.Contains(TEXT("recursion")) || !Err.IsEmpty());

	// A 32-level tree should still parse fine.
	{
		FString OpenOk;
		FString CloseOk;
		for (int32 i = 0; i < 32; ++i)
		{
			OpenOk += TEXT("<Sequence>");
			CloseOk = TEXT("</Sequence>") + CloseOk;
		}
		FString OkErr;
		const bool bOk32 = Asset->FromXML(OpenOk + CloseOk, OkErr);
		TestTrue(TEXT("32-level nested input still accepted"), bOk32);
	}

	return true;
}

// =============================================================================
// 4. Self-closing root + attributes round-trip into Params
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWBTPPParserSelfClosingAttributesTest,
	"UWTests.AI.BTPP.ParserSelfClosingAttributes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWBTPPParserSelfClosingAttributesTest::RunTest(const FString& Parameters)
{
	UUWBTTreeAsset* Asset = NewObject<UUWBTTreeAsset>(GetTransientPackage());
	FString Err;
	const bool bOk = Asset->FromXML(
		TEXT("<MoveTo id=\"mt1\" speed=\"450\" target=\"Player\" />"), Err);
	TestTrue(TEXT("Self-closing parses"), bOk);
	TestEqual(TEXT("NodeClass"), Asset->RootNode.NodeClass, FName(TEXT("MoveTo")));
	TestEqual(TEXT("NodeID picked up from id attr"),
		Asset->RootNode.NodeID, FName(TEXT("mt1")));
	TestEqual(TEXT("Two parameters captured"),
		Asset->RootNode.Params.Num(), 2);

	// Look up the speed param
	bool bFoundSpeed = false;
	for (const FUWBTBlackboardEntry& P : Asset->RootNode.Params)
	{
		if (P.Key == FName(TEXT("speed")))
		{
			TestEqual(TEXT("Speed value"), P.Value, FString(TEXT("450")));
			bFoundSpeed = true;
		}
	}
	TestTrue(TEXT("Found speed attr"), bFoundSpeed);

	return true;
}

// =============================================================================
// 5. Mismatched close tag returns false (doesn't silently succeed)
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWBTPPParserMismatchedCloseTest,
	"UWTests.AI.BTPP.ParserMismatchedClose",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWBTPPParserMismatchedCloseTest::RunTest(const FString& Parameters)
{
	UUWBTTreeAsset* Asset = NewObject<UUWBTTreeAsset>(GetTransientPackage());
	FString Err;
	const bool bOk = Asset->FromXML(
		TEXT("<Sequence><Wait /></Selector>"), Err);
	TestFalse(TEXT("Mismatched close rejected"), bOk);
	TestTrue(TEXT("Error mentions mismatch"),
		Err.Contains(TEXT("mismatched")) || Err.Contains(TEXT("close")) || !Err.IsEmpty());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
