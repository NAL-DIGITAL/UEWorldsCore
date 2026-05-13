// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Incremental/UWBigNumber.h"
#include "Misc/AutomationTest.h"

/**
 * Header-only automation tests for FUWBigNumber.
 *
 * Lives in the UWProgression public folder so any module that already depends
 * on UWProgression (UWTests, UWAIEditor, etc.) can pick the tests up by
 * including this header from a single TU. The IMPLEMENT_SIMPLE_AUTOMATION_TEST
 * macro registers the tests with UE's automation framework via static
 * initialization — including the header from a .cpp in any module that's
 * linked into the editor build is sufficient to make them run.
 */

// ============================================================================
// Construction & Normalization
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWBigNumberNormalization,
	"UEWorlds.Progression.Incremental.BigNumber.Normalize",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

inline bool FUWBigNumberNormalization::RunTest(const FString& Parameters)
{
	// 12.5e+10 should normalize to 1.25e+11.
	FUWBigNumber A(12.5, 10);
	TestEqual(TEXT("12.5e+10 mantissa normalised"), A.Mantissa, 1.25, 1.e-4);
	TestEqual(TEXT("12.5e+10 exponent normalised"), A.Exponent, static_cast<int64>(11));

	FUWBigNumber B(0.0125, 5);
	TestEqual(TEXT("0.0125e5 mantissa normalised"), B.Mantissa, 1.25, 1.e-4);
	TestEqual(TEXT("0.0125e5 exponent normalised"), B.Exponent, static_cast<int64>(3));

	FUWBigNumber Z = FUWBigNumber::FromDouble(0.0);
	TestTrue(TEXT("Zero IsZero"), Z.IsZero());
	TestEqual(TEXT("Zero exponent"), Z.Exponent, static_cast<int64>(0));

	FUWBigNumber Neg = FUWBigNumber::FromDouble(-1234.5);
	TestEqual(TEXT("Negative mantissa sign preserved"), Neg.Mantissa, -1.2345, 1e-9);
	TestEqual(TEXT("Negative exponent"), Neg.Exponent, static_cast<int64>(3));

	return true;
}

// ============================================================================
// Arithmetic
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWBigNumberArithmetic,
	"UEWorlds.Progression.Incremental.BigNumber.Arithmetic",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

inline bool FUWBigNumberArithmetic::RunTest(const FString& Parameters)
{
	// 1e100 * 1e100 = 1e200
	const FUWBigNumber A(1.0, 100);
	const FUWBigNumber B(1.0, 100);
	const FUWBigNumber Prod = A * B;
	TestEqual(TEXT("1e100 * 1e100 mantissa"), Prod.Mantissa, 1.0, 1.e-4);
	TestEqual(TEXT("1e100 * 1e100 exponent"), Prod.Exponent, static_cast<int64>(200));

	// X + 0 = X
	const FUWBigNumber X = FUWBigNumber::FromDouble(42.0);
	const FUWBigNumber Sum = X + FUWBigNumber::Zero();
	TestTrue(TEXT("X + 0 == X"), Sum == X);

	// 0 + X = X (commutativity sanity)
	const FUWBigNumber Sum2 = FUWBigNumber::Zero() + X;
	TestTrue(TEXT("0 + X == X"), Sum2 == X);

	// Subtraction sanity
	const FUWBigNumber Diff = X - X;
	TestTrue(TEXT("X - X == 0"), Diff.IsZero());

	// Mixed-magnitude addition: 1e10 + 5 ≈ 1e10, but 1.0000000005e10 within float tolerance
	const FUWBigNumber Mixed = FUWBigNumber(1.0, 10) + FUWBigNumber::FromDouble(5.0);
	TestEqual(TEXT("1e10 + 5 exponent"), Mixed.Exponent, static_cast<int64>(10));
	TestTrue(TEXT("1e10 + 5 mantissa near 1"), FMath::Abs(Mixed.Mantissa - 1.0) < 1e-8);

	// Division: 1e200 / 1e100 = 1e100
	const FUWBigNumber Quot = FUWBigNumber(1.0, 200) / FUWBigNumber(1.0, 100);
	TestEqual(TEXT("1e200 / 1e100 exponent"), Quot.Exponent, static_cast<int64>(100));
	TestEqual(TEXT("1e200 / 1e100 mantissa"), Quot.Mantissa, 1.0, 1.e-4);

	// Division by zero is non-fatal and returns zero.
	const FUWBigNumber DivZero = X / FUWBigNumber::Zero();
	TestTrue(TEXT("X / 0 collapses to zero"), DivZero.IsZero());

	// Compound: (2e50)^2 = 4e100
	const FUWBigNumber Squared = FUWBigNumber(2.0, 50).Pow(2.0);
	TestEqual(TEXT("(2e50)^2 exponent"), Squared.Exponent, static_cast<int64>(100));
	TestEqual(TEXT("(2e50)^2 mantissa"), Squared.Mantissa, 4.0, 1e-9);

	return true;
}

// ============================================================================
// Comparison
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWBigNumberCompare,
	"UEWorlds.Progression.Incremental.BigNumber.Compare",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

inline bool FUWBigNumberCompare::RunTest(const FString& Parameters)
{
	const FUWBigNumber Small(1.0, 5);     // 1e5
	const FUWBigNumber Big(1.0, 50);      // 1e50
	const FUWBigNumber Equal(1.0, 50);    // 1e50
	const FUWBigNumber Negative(-1.0, 5); // -1e5

	TestTrue(TEXT("1e5 < 1e50"), Small < Big);
	TestTrue(TEXT("1e50 > 1e5"), Big > Small);
	TestTrue(TEXT("1e50 == 1e50"), Big == Equal);
	TestFalse(TEXT("1e50 != 1e5"), Big == Small);
	TestTrue(TEXT("-1e5 < 1e5"), Negative < Small);
	TestTrue(TEXT("1e5 > -1e5"), Small > Negative);

	// Compare() trichotomy
	TestEqual(TEXT("Compare equal"), Big.Compare(Equal), 0);
	TestEqual(TEXT("Compare less"), Small.Compare(Big), -1);
	TestEqual(TEXT("Compare greater"), Big.Compare(Small), 1);

	// Tolerance: arithmetic should round-trip equality.
	const FUWBigNumber A = FUWBigNumber::FromDouble(1.0) / FUWBigNumber::FromDouble(3.0) * FUWBigNumber::FromDouble(3.0);
	const FUWBigNumber One = FUWBigNumber::One();
	TestTrue(TEXT("1/3 * 3 == 1 within tolerance"), A == One);

	return true;
}

// ============================================================================
// Formatting
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWBigNumberFormat,
	"UEWorlds.Progression.Incremental.BigNumber.Format",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

inline bool FUWBigNumberFormat::RunTest(const FString& Parameters)
{
	// Small numbers print as decimals (within the small-magnitude window).
	const FUWBigNumber Small = FUWBigNumber::FromDouble(123.45);
	TestEqual(TEXT("123.45 format"), Small.ToString(2, true), FString(TEXT("123.45")));

	// Million suffix
	const FUWBigNumber Million = FUWBigNumber::FromDouble(2'500'000.0);
	TestEqual(TEXT("2.5M format"), Million.ToString(2, true), FString(TEXT("2.50M")));

	// Scientific fallback for very large numbers
	const FUWBigNumber Huge(1.23, 200);
	const FString HugeStr = Huge.ToString(2, true);
	TestTrue(TEXT("1.23e200 formatted as scientific"), HugeStr.Contains(TEXT("e+200")));

	// Zero formats cleanly
	TestEqual(TEXT("Zero formats as 0"), FUWBigNumber::Zero().ToString(2, true), FString(TEXT("0")));

	// Parse round-trip
	const FUWBigNumber Parsed = FUWBigNumber::FromString(TEXT("1.5e10"));
	TestEqual(TEXT("Parse 1.5e10 mantissa"), Parsed.Mantissa, 1.5, 1.e-4);
	TestEqual(TEXT("Parse 1.5e10 exponent"), Parsed.Exponent, static_cast<int64>(10));

	const FUWBigNumber ParsedSuffix = FUWBigNumber::FromString(TEXT("3.5M"));
	TestEqual(TEXT("Parse 3.5M mantissa"), ParsedSuffix.Mantissa, 3.5, 1.e-4);
	TestEqual(TEXT("Parse 3.5M exponent"), ParsedSuffix.Exponent, static_cast<int64>(6));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
