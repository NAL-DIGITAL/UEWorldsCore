// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "UWBigNumber.generated.h"

/**
 * Big-number representation for idle / incremental games.
 *
 * Stores values as Mantissa * 10^Exponent, where 1.0 <= |Mantissa| < 10.0
 * after Normalize(), giving roughly 15-16 significant digits and a usable
 * range of about [1e-9_223_372_036_854_775_808, 1e+9_223_372_036_854_775_807].
 *
 * Inspired by OmegaNum / break_infinity.js. Designed for idle game state where
 * normal double precision arithmetic overflows (production rates of 10^150+
 * per second are common in long-running clickers).
 *
 * NOT designed for cryptography, scientific computing, or anywhere absolute
 * precision matters: arithmetic on widely differing exponents loses precision
 * the same way doubles do.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWBigNumber
{
	GENERATED_BODY()

	/** Mantissa. Canonical form keeps 1.0 <= |M| < 10.0 (zero is special-cased to 0/0). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BigNumber")
	double Mantissa = 0.0;

	/** Base-10 exponent. Zero values are normalized to Mantissa = 0, Exponent = 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BigNumber")
	int64 Exponent = 0;

	FUWBigNumber()
		: Mantissa(0.0)
		, Exponent(0)
	{}

	FUWBigNumber(double InMantissa, int64 InExponent)
		: Mantissa(InMantissa)
		, Exponent(InExponent)
	{
		Normalize();
	}

	/** Construct from a regular double. Handles ±0, ±inf, NaN. */
	static FUWBigNumber FromDouble(double Value);

	/** Parse from text. Accepts "1.23e+45", "12.5e10", "1.23", "1.23M", "1B", etc. */
	static FUWBigNumber FromString(const FString& Text);

	/** Zero constant (canonical form). */
	static FUWBigNumber Zero() { return FUWBigNumber(0.0, 0); }

	/** One constant. */
	static FUWBigNumber One() { return FUWBigNumber(1.0, 0); }

	/**
	 * Normalize Mantissa into [1.0, 10.0) (or (-10.0, -1.0] for negatives).
	 * Zero stays as Mantissa=0, Exponent=0. Non-finite values collapse to zero.
	 */
	void Normalize();

	/** True when the value is exactly zero (after normalization). */
	bool IsZero() const { return Mantissa == 0.0; }

	/** True when the value is strictly negative. */
	bool IsNegative() const { return Mantissa < 0.0; }

	/** Returns a copy with the sign flipped. */
	FUWBigNumber Negated() const
	{
		return FUWBigNumber(-Mantissa, Exponent);
	}

	/**
	 * Attempt conversion back to double. Saturates at +/-DBL_MAX when the
	 * exponent is too large rather than producing infinity.
	 */
	double ToDouble() const;

	/** Returns log10(|value|). Zero returns -INFINITY. */
	double Log10() const;

	/** Raise to a real-valued exponent. Negative bases with non-integer exponents return zero. */
	FUWBigNumber Pow(double Exp) const;

	/**
	 * Format as a human-readable string.
	 *
	 * @param Precision Number of digits after the decimal point in the mantissa portion.
	 * @param bUseSuffix When true (default), small magnitudes use K/M/B/T/Qa/Qi/Sx/Sp/Oc/No/Dc/UDc/...
	 *                  suffixes (up to about 1e303). Larger values always fall back to scientific.
	 */
	FString ToString(int32 Precision = 2, bool bUseSuffix = true) const;

	// --- Operators (member forms; non-member forms below for double/int RHS) ---

	FUWBigNumber operator+(const FUWBigNumber& Other) const;
	FUWBigNumber operator-(const FUWBigNumber& Other) const;
	FUWBigNumber operator*(const FUWBigNumber& Other) const;
	FUWBigNumber operator/(const FUWBigNumber& Other) const;
	FUWBigNumber operator-() const { return Negated(); }

	FUWBigNumber& operator+=(const FUWBigNumber& Other) { *this = *this + Other; return *this; }
	FUWBigNumber& operator-=(const FUWBigNumber& Other) { *this = *this - Other; return *this; }
	FUWBigNumber& operator*=(const FUWBigNumber& Other) { *this = *this * Other; return *this; }
	FUWBigNumber& operator/=(const FUWBigNumber& Other) { *this = *this / Other; return *this; }

	bool operator==(const FUWBigNumber& Other) const;
	bool operator!=(const FUWBigNumber& Other) const { return !(*this == Other); }
	bool operator<(const FUWBigNumber& Other) const;
	bool operator>(const FUWBigNumber& Other) const { return Other < *this; }
	bool operator<=(const FUWBigNumber& Other) const { return !(Other < *this); }
	bool operator>=(const FUWBigNumber& Other) const { return !(*this < Other); }

	/**
	 * Tri-state comparison: -1 if less than, 0 if (approximately) equal, +1 if greater.
	 * Tolerates ~1e-12 relative drift to avoid spurious inequalities after arithmetic.
	 */
	int32 Compare(const FUWBigNumber& Other) const;

	/** UE serialization hook so the struct can be saved with FMemoryWriter/Reader directly. */
	bool Serialize(FArchive& Ar);

	friend FArchive& operator<<(FArchive& Ar, FUWBigNumber& Value)
	{
		Ar << Value.Mantissa;
		Ar << Value.Exponent;
		return Ar;
	}
};

template<>
struct TStructOpsTypeTraits<FUWBigNumber> : public TStructOpsTypeTraitsBase2<FUWBigNumber>
{
	enum
	{
		WithSerializer = true,
		WithIdenticalViaEquality = true,
	};
};

// --- Convenience scalar overloads ---

FORCEINLINE FUWBigNumber operator+(const FUWBigNumber& A, double B) { return A + FUWBigNumber::FromDouble(B); }
FORCEINLINE FUWBigNumber operator+(double A, const FUWBigNumber& B) { return FUWBigNumber::FromDouble(A) + B; }
FORCEINLINE FUWBigNumber operator-(const FUWBigNumber& A, double B) { return A - FUWBigNumber::FromDouble(B); }
FORCEINLINE FUWBigNumber operator-(double A, const FUWBigNumber& B) { return FUWBigNumber::FromDouble(A) - B; }
FORCEINLINE FUWBigNumber operator*(const FUWBigNumber& A, double B) { return A * FUWBigNumber::FromDouble(B); }
FORCEINLINE FUWBigNumber operator*(double A, const FUWBigNumber& B) { return FUWBigNumber::FromDouble(A) * B; }
FORCEINLINE FUWBigNumber operator/(const FUWBigNumber& A, double B) { return A / FUWBigNumber::FromDouble(B); }
FORCEINLINE FUWBigNumber operator/(double A, const FUWBigNumber& B) { return FUWBigNumber::FromDouble(A) / B; }

/**
 * Blueprint-accessible wrappers around FUWBigNumber arithmetic.
 *
 * Operators on USTRUCTs aren't reachable from Blueprints, so this library
 * exposes Add/Subtract/Multiply/Divide/Compare/Format as UFUNCTIONs. C++
 * callers should use the operator overloads directly — they're faster and
 * read more naturally.
 */
UCLASS()
class UWPROGRESSION_API UUWBigNumberLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "UW|BigNumber", meta = (DisplayName = "Make BigNumber (Double)"))
	static FUWBigNumber MakeFromDouble(double Value) { return FUWBigNumber::FromDouble(Value); }

	UFUNCTION(BlueprintPure, Category = "UW|BigNumber", meta = (DisplayName = "Make BigNumber (String)"))
	static FUWBigNumber MakeFromString(const FString& Text) { return FUWBigNumber::FromString(Text); }

	UFUNCTION(BlueprintPure, Category = "UW|BigNumber")
	static double ToDouble(const FUWBigNumber& Value) { return Value.ToDouble(); }

	UFUNCTION(BlueprintPure, Category = "UW|BigNumber")
	static FString Format(const FUWBigNumber& Value, int32 Precision = 2, bool bUseSuffix = true)
	{
		return Value.ToString(Precision, bUseSuffix);
	}

	UFUNCTION(BlueprintPure, Category = "UW|BigNumber", meta = (DisplayName = "Add (BigNumber)", CompactNodeTitle = "+"))
	static FUWBigNumber Add(const FUWBigNumber& A, const FUWBigNumber& B) { return A + B; }

	UFUNCTION(BlueprintPure, Category = "UW|BigNumber", meta = (DisplayName = "Subtract (BigNumber)", CompactNodeTitle = "-"))
	static FUWBigNumber Subtract(const FUWBigNumber& A, const FUWBigNumber& B) { return A - B; }

	UFUNCTION(BlueprintPure, Category = "UW|BigNumber", meta = (DisplayName = "Multiply (BigNumber)", CompactNodeTitle = "*"))
	static FUWBigNumber Multiply(const FUWBigNumber& A, const FUWBigNumber& B) { return A * B; }

	UFUNCTION(BlueprintPure, Category = "UW|BigNumber", meta = (DisplayName = "Divide (BigNumber)", CompactNodeTitle = "/"))
	static FUWBigNumber Divide(const FUWBigNumber& A, const FUWBigNumber& B) { return A / B; }

	UFUNCTION(BlueprintPure, Category = "UW|BigNumber", meta = (DisplayName = "Compare (BigNumber)"))
	static int32 Compare(const FUWBigNumber& A, const FUWBigNumber& B) { return A.Compare(B); }

	UFUNCTION(BlueprintPure, Category = "UW|BigNumber")
	static bool Less(const FUWBigNumber& A, const FUWBigNumber& B) { return A < B; }

	UFUNCTION(BlueprintPure, Category = "UW|BigNumber")
	static bool Greater(const FUWBigNumber& A, const FUWBigNumber& B) { return A > B; }

	UFUNCTION(BlueprintPure, Category = "UW|BigNumber")
	static bool Equal(const FUWBigNumber& A, const FUWBigNumber& B) { return A == B; }

	UFUNCTION(BlueprintPure, Category = "UW|BigNumber")
	static FUWBigNumber Power(const FUWBigNumber& A, double Exp) { return A.Pow(Exp); }

	UFUNCTION(BlueprintPure, Category = "UW|BigNumber")
	static double Log10(const FUWBigNumber& A) { return A.Log10(); }

	UFUNCTION(BlueprintPure, Category = "UW|BigNumber")
	static bool IsZero(const FUWBigNumber& A) { return A.IsZero(); }

	UFUNCTION(BlueprintPure, Category = "UW|BigNumber")
	static FUWBigNumber Zero() { return FUWBigNumber::Zero(); }

	UFUNCTION(BlueprintPure, Category = "UW|BigNumber")
	static FUWBigNumber One() { return FUWBigNumber::One(); }
};
