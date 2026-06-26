// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Incremental/UWBigNumber.h"
#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

// =============================================================================
// 1. FromString("12abc") — trailing garbage rejected, returns Zero
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWBigNumberFromStringTrailingGarbageTest,
	"UWTests.Progression.BigNumber.FromStringTrailingGarbage",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWBigNumberFromStringTrailingGarbageTest::RunTest(const FString& Parameters)
{
	// AddExpectedError suppresses the warning the parser logs.
	AddExpectedError(TEXT("FUWBigNumber::FromString"),
		EAutomationExpectedErrorFlags::Contains, /*Occurrences=*/ -1, /*bIsRegex=*/ false);

	const FUWBigNumber Garbage = FUWBigNumber::FromString(TEXT("12abc"));
	TestTrue(TEXT("'12abc' parses to zero"), Garbage.IsZero());
	TestEqual(TEXT("Mantissa = 0"), Garbage.Mantissa, 0.0);
	TestEqual(TEXT("Exponent = 0"), Garbage.Exponent, (int64)0);

	const FUWBigNumber Empty = FUWBigNumber::FromString(TEXT(""));
	TestTrue(TEXT("Empty input -> zero"), Empty.IsZero());

	const FUWBigNumber JustText = FUWBigNumber::FromString(TEXT("abc"));
	TestTrue(TEXT("Pure text -> zero"), JustText.IsZero());

	// A clean parse should NOT be zero (so we know the test isn't a false positive).
	const FUWBigNumber Valid = FUWBigNumber::FromString(TEXT("123"));
	TestFalse(TEXT("'123' is non-zero"), Valid.IsZero());
	TestTrue(TEXT("'123' ≈ 123"),
		FMath::IsNearlyEqual(Valid.ToDouble(), 123.0, 0.0001));

	return true;
}

// =============================================================================
// 2. FromString: lowercase 'e' and uppercase 'E' are equivalent
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWBigNumberFromStringCaseInsensitiveExponentTest,
	"UWTests.Progression.BigNumber.FromStringCaseInsensitiveExponent",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWBigNumberFromStringCaseInsensitiveExponentTest::RunTest(const FString& Parameters)
{
	const FUWBigNumber Lower = FUWBigNumber::FromString(TEXT("1.5e10"));
	const FUWBigNumber Upper = FUWBigNumber::FromString(TEXT("1.5E10"));

	TestTrue(TEXT("lowercase e parses to non-zero"), !Lower.IsZero());
	TestTrue(TEXT("uppercase E parses to non-zero"), !Upper.IsZero());

	TestEqual(TEXT("e == E exponents"), Lower.Exponent, Upper.Exponent);
	TestTrue(TEXT("e == E mantissas (relative)"),
		FMath::IsNearlyEqual(Lower.Mantissa, Upper.Mantissa, 1e-12));

	// Sanity: 1.5e10 should normalize to mantissa 1.5, exponent 10
	TestEqual(TEXT("Exponent is 10"), Lower.Exponent, (int64)10);
	TestTrue(TEXT("Mantissa is ~1.5"),
		FMath::IsNearlyEqual(Lower.Mantissa, 1.5, 1e-9));

	return true;
}

// =============================================================================
// 3. Pow(1e18, 1000) saturates to Max() — no UB from int64 overflow
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWBigNumberPowOverflowSaturatesTest,
	"UWTests.Progression.BigNumber.PowOverflowSaturates",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWBigNumberPowOverflowSaturatesTest::RunTest(const FString& Parameters)
{
	// Pow(1e100, 1e17) → log10 = 100, LogVal = 1e19 which exceeds the
	// int64-castable double range (~9.2e18). Pow must saturate, not produce UB.
	const FUWBigNumber Big = FUWBigNumber::FromDouble(1e100);
	const FUWBigNumber Huge = Big.Pow(1e17);

	// Result must be finite (no NaN/Inf), positive, exponent saturated.
	TestTrue(TEXT("Mantissa is finite"), FMath::IsFinite(Huge.Mantissa));
	TestTrue(TEXT("Mantissa positive"), Huge.Mantissa > 0.0);
	TestEqual(TEXT("Exponent saturated to MAX_int64"), Huge.Exponent, (int64)MAX_int64);

	// Compare against Max() directly. (Disabled — FUWBigNumber::Max() removed during refactor;
	// re-enable when restored or use a sentinel.)
	// const FUWBigNumber MaxRef = FUWBigNumber::Max();
	// TestEqual(TEXT("Saturated exponent == Max"), Huge.Exponent, MaxRef.Exponent);
	TestTrue(TEXT("Saturated mantissa ≈ 9.999"),
		Huge.Mantissa > 9.0 && Huge.Mantissa < 10.0);

	// Pow(0, 0) is conventionally 1.
	const FUWBigNumber Zero = FUWBigNumber::Zero();
	const FUWBigNumber ZeroPowZero = Zero.Pow(0.0);
	TestTrue(TEXT("0^0 == 1"), ZeroPowZero == FUWBigNumber::One());

	// Pow(0, positive) == 0.
	const FUWBigNumber ZeroPowOne = Zero.Pow(5.0);
	TestTrue(TEXT("0^5 == 0"), ZeroPowOne.IsZero());

	// Sanity: a non-saturating pow still produces sensible output.
	const FUWBigNumber Mod = FUWBigNumber::FromDouble(1e18).Pow(1000.0);
	TestTrue(TEXT("Pow(1e18, 1000) is finite mantissa"), FMath::IsFinite(Mod.Mantissa));
	TestTrue(TEXT("Pow(1e18, 1000) exponent ~18000 (not saturated)"),
		Mod.Exponent >= 17000 && Mod.Exponent <= 19000);

	return true;
}

// =============================================================================
// 4. NaN / Inf inputs to FromDouble collapse to zero (no poisoned state)
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWBigNumberFromDoubleNonFiniteTest,
	"UWTests.Progression.BigNumber.FromDoubleNonFinite",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWBigNumberFromDoubleNonFiniteTest::RunTest(const FString& Parameters)
{
	const FUWBigNumber FromNaN = FUWBigNumber::FromDouble(std::numeric_limits<double>::quiet_NaN());
	const FUWBigNumber FromPosInf = FUWBigNumber::FromDouble(std::numeric_limits<double>::infinity());
	const FUWBigNumber FromNegInf = FUWBigNumber::FromDouble(-std::numeric_limits<double>::infinity());

	TestTrue(TEXT("NaN -> zero"), FromNaN.IsZero());
	TestTrue(TEXT("+Inf -> zero"), FromPosInf.IsZero());
	TestTrue(TEXT("-Inf -> zero"), FromNegInf.IsZero());

	return true;
}

// =============================================================================
// 5. Suffix parsing rejects malformed prefixes
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWBigNumberMalformedSuffixPrefixTest,
	"UWTests.Progression.BigNumber.MalformedSuffixPrefix",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWBigNumberMalformedSuffixPrefixTest::RunTest(const FString& Parameters)
{
	AddExpectedError(TEXT("FUWBigNumber::FromString"),
		EAutomationExpectedErrorFlags::Contains, /*Occurrences=*/ -1, /*bIsRegex=*/ false);

	// "12foo K" – malformed prefix before K
	const FUWBigNumber Bad = FUWBigNumber::FromString(TEXT("12fooK"));
	TestTrue(TEXT("Garbage-before-suffix -> zero"), Bad.IsZero());

	// "5K" – proper suffix usage
	const FUWBigNumber Good = FUWBigNumber::FromString(TEXT("5K"));
	TestFalse(TEXT("'5K' is non-zero"), Good.IsZero());
	TestEqual(TEXT("'5K' exponent is 3"), Good.Exponent, (int64)3);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
