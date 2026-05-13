// Copyright NALWorlds Team. All Rights Reserved.

#include "Incremental/UWBigNumber.h"

#include "Math/UnrealMathUtility.h"

#include <cmath>
#include <cfloat>
#include <limits>

namespace UWBigNumberInternal
{
	// Above ~15 orders of magnitude apart, addition/subtraction is dominated
	// by the larger operand. We treat the smaller one as zero to avoid
	// pointless precision-loss arithmetic.
	constexpr int64 AddDropThreshold = 17;

	// Relative tolerance for equality / comparison after arithmetic. Mantissas
	// drift on the order of DBL_EPSILON (~2.2e-16) per op; we use ~1e-12 so
	// chained operations stay equal to closed-form references.
	constexpr double EqualityTolerance = 1e-12;

	// Common short-scale suffixes for the K/M/B/T ladder, then the standard
	// "...illion" series (Qa = quadrillion, Qi = quintillion, ...). Beyond the
	// table we fall back to scientific notation.
	static const TCHAR* const kSuffixes[] = {
		TEXT(""),    // 1e0
		TEXT("K"),   // 1e3
		TEXT("M"),   // 1e6
		TEXT("B"),   // 1e9
		TEXT("T"),   // 1e12
		TEXT("Qa"),  // 1e15
		TEXT("Qi"),  // 1e18
		TEXT("Sx"),  // 1e21
		TEXT("Sp"),  // 1e24
		TEXT("Oc"),  // 1e27
		TEXT("No"),  // 1e30
		TEXT("Dc"),  // 1e33
		TEXT("UDc"), // 1e36
		TEXT("DDc"), // 1e39
		TEXT("TDc"), // 1e42
		TEXT("QaDc"),// 1e45
		TEXT("QiDc"),// 1e48
		TEXT("SxDc"),// 1e51
		TEXT("SpDc"),// 1e54
		TEXT("OcDc"),// 1e57
		TEXT("NoDc"),// 1e60
		TEXT("Vg"),  // 1e63
	};
	constexpr int32 kSuffixCount = UE_ARRAY_COUNT(kSuffixes);
}

void FUWBigNumber::Normalize()
{
	using namespace UWBigNumberInternal;

	if (!FMath::IsFinite(Mantissa))
	{
		// NaN / +/-Inf collapse to zero — better than propagating poisoned state.
		Mantissa = 0.0;
		Exponent = 0;
		return;
	}

	if (Mantissa == 0.0)
	{
		Exponent = 0;
		return;
	}

	const double Abs = FMath::Abs(Mantissa);
	// log10 + floor gives us the exponent shift; the cheaper while-loop
	// would oscillate on values like 9.9999999...
	const double Log = FMath::LogX(10.0, Abs);
	const int64 Shift = static_cast<int64>(FMath::FloorToDouble(Log));

	if (Shift != 0)
	{
		Mantissa /= FMath::Pow(10.0, static_cast<double>(Shift));
		Exponent += Shift;
	}

	// Guard against floating-point drift pushing us just past 10 or just below 1.
	const double NewAbs = FMath::Abs(Mantissa);
	if (NewAbs >= 10.0)
	{
		Mantissa *= 0.1;
		Exponent += 1;
	}
	else if (NewAbs < 1.0 && NewAbs > 0.0)
	{
		Mantissa *= 10.0;
		Exponent -= 1;
	}
}

FUWBigNumber FUWBigNumber::FromDouble(double Value)
{
	if (!FMath::IsFinite(Value) || Value == 0.0)
	{
		return FUWBigNumber::Zero();
	}
	FUWBigNumber Result;
	Result.Mantissa = Value;
	Result.Exponent = 0;
	Result.Normalize();
	return Result;
}

FUWBigNumber FUWBigNumber::FromString(const FString& Text)
{
	FString Trimmed = Text;
	Trimmed.TrimStartAndEndInline();
	if (Trimmed.IsEmpty())
	{
		return FUWBigNumber::Zero();
	}

	// Scientific notation first: "<mantissa>e<exponent>"
	int32 EIdx;
	if (Trimmed.FindChar(TEXT('e'), EIdx) || Trimmed.FindChar(TEXT('E'), EIdx))
	{
		const FString MantissaStr = Trimmed.Left(EIdx);
		const FString ExpStr = Trimmed.Mid(EIdx + 1);
		const double M = FCString::Atod(*MantissaStr);
		const int64 E = FCString::Atoi64(*ExpStr);
		FUWBigNumber Result;
		Result.Mantissa = M;
		Result.Exponent = E;
		Result.Normalize();
		return Result;
	}

	// Suffix-style: strip a trailing K/M/B/T/... if present.
	struct FSuffixEntry { const TCHAR* Tag; int32 Decades; };
	static const FSuffixEntry SuffixTable[] = {
		// Longest first so "QaDc" beats "Qa".
		{ TEXT("QaDc"), 45 }, { TEXT("QiDc"), 48 }, { TEXT("SxDc"), 51 },
		{ TEXT("SpDc"), 54 }, { TEXT("OcDc"), 57 }, { TEXT("NoDc"), 60 },
		{ TEXT("UDc"), 36 },  { TEXT("DDc"), 39 },  { TEXT("TDc"), 42 },
		{ TEXT("Vg"), 63 },   { TEXT("Dc"), 33 },   { TEXT("No"), 30 },
		{ TEXT("Oc"), 27 },   { TEXT("Sp"), 24 },   { TEXT("Sx"), 21 },
		{ TEXT("Qi"), 18 },   { TEXT("Qa"), 15 },
		{ TEXT("T"), 12 },    { TEXT("B"), 9 },     { TEXT("M"), 6 }, { TEXT("K"), 3 },
	};

	for (const FSuffixEntry& Entry : SuffixTable)
	{
		if (Trimmed.EndsWith(Entry.Tag, ESearchCase::CaseSensitive))
		{
			const FString NumberPart = Trimmed.LeftChop(FCString::Strlen(Entry.Tag));
			const double M = FCString::Atod(*NumberPart);
			FUWBigNumber Result;
			Result.Mantissa = M;
			Result.Exponent = Entry.Decades;
			Result.Normalize();
			return Result;
		}
	}

	// Plain decimal number.
	return FromDouble(FCString::Atod(*Trimmed));
}

double FUWBigNumber::ToDouble() const
{
	if (Mantissa == 0.0)
	{
		return 0.0;
	}
	// Doubles top out around 1e308; clamp so we never produce inf.
	if (Exponent > 308)
	{
		return Mantissa < 0.0 ? -DBL_MAX : DBL_MAX;
	}
	if (Exponent < -308)
	{
		return 0.0;
	}
	return Mantissa * FMath::Pow(10.0, static_cast<double>(Exponent));
}

double FUWBigNumber::Log10() const
{
	if (Mantissa == 0.0)
	{
		return -std::numeric_limits<double>::infinity();
	}
	return FMath::LogX(10.0, FMath::Abs(Mantissa)) + static_cast<double>(Exponent);
}

FUWBigNumber FUWBigNumber::Pow(double Exp) const
{
	if (Mantissa == 0.0)
	{
		return Exp == 0.0 ? FUWBigNumber::One() : FUWBigNumber::Zero();
	}
	// Negative bases only support integer exponents; otherwise we'd return complex numbers.
	if (Mantissa < 0.0 && FMath::Fmod(Exp, 1.0) != 0.0)
	{
		return FUWBigNumber::Zero();
	}

	// Compute log10(|value|) * Exp, then split back into mantissa/exponent.
	const double LogVal = Log10() * Exp;
	const double FloorLog = FMath::FloorToDouble(LogVal);
	const double Frac = LogVal - FloorLog;
	const double NewMantissa = FMath::Pow(10.0, Frac) * ((Mantissa < 0.0 && FMath::Fmod(Exp, 2.0) != 0.0) ? -1.0 : 1.0);

	FUWBigNumber Result;
	Result.Mantissa = NewMantissa;
	Result.Exponent = static_cast<int64>(FloorLog);
	Result.Normalize();
	return Result;
}

FString FUWBigNumber::ToString(int32 Precision, bool bUseSuffix) const
{
	using namespace UWBigNumberInternal;

	if (Mantissa == 0.0)
	{
		return TEXT("0");
	}

	Precision = FMath::Clamp(Precision, 0, 16);

	// Values that fit comfortably inside double precision can be printed natively.
	if (Exponent >= -3 && Exponent < 6)
	{
		const double V = ToDouble();
		return FString::Printf(TEXT("%.*f"), Precision, V);
	}

	if (bUseSuffix && Exponent >= 0)
	{
		// Group of three matters because the suffix table is every 3 decades.
		const int64 SuffixIndex64 = Exponent / 3;
		if (SuffixIndex64 < kSuffixCount)
		{
			const int32 SuffixIndex = static_cast<int32>(SuffixIndex64);
			const int32 ExtraDecades = static_cast<int32>(Exponent - SuffixIndex * 3);
			const double Display = Mantissa * FMath::Pow(10.0, static_cast<double>(ExtraDecades));
			return FString::Printf(TEXT("%.*f%s"), Precision, Display, kSuffixes[SuffixIndex]);
		}
	}

	// Scientific fallback. Sign formatting matches the JS convention "1.23e+45".
	const TCHAR* ExpSign = Exponent < 0 ? TEXT("-") : TEXT("+");
	const int64 AbsExp = Exponent < 0 ? -Exponent : Exponent;
	return FString::Printf(TEXT("%.*fe%s%lld"), Precision, Mantissa, ExpSign, static_cast<long long>(AbsExp));
}

FUWBigNumber FUWBigNumber::operator+(const FUWBigNumber& Other) const
{
	using namespace UWBigNumberInternal;

	if (Mantissa == 0.0) return Other;
	if (Other.Mantissa == 0.0) return *this;

	// If the exponents differ enormously, the smaller term vanishes within
	// double precision — adding it would only inject noise.
	const int64 Delta = Exponent - Other.Exponent;
	if (Delta > AddDropThreshold) return *this;
	if (Delta < -AddDropThreshold) return Other;

	// Align both mantissas to the larger exponent before summing.
	double LhsM = Mantissa;
	double RhsM = Other.Mantissa;
	int64 BaseE = Exponent;
	if (Delta >= 0)
	{
		RhsM *= FMath::Pow(10.0, static_cast<double>(-Delta));
	}
	else
	{
		LhsM *= FMath::Pow(10.0, static_cast<double>(Delta));
		BaseE = Other.Exponent;
	}

	FUWBigNumber Result;
	Result.Mantissa = LhsM + RhsM;
	Result.Exponent = BaseE;
	Result.Normalize();
	return Result;
}

FUWBigNumber FUWBigNumber::operator-(const FUWBigNumber& Other) const
{
	return *this + Other.Negated();
}

FUWBigNumber FUWBigNumber::operator*(const FUWBigNumber& Other) const
{
	if (Mantissa == 0.0 || Other.Mantissa == 0.0)
	{
		return FUWBigNumber::Zero();
	}
	FUWBigNumber Result;
	Result.Mantissa = Mantissa * Other.Mantissa;
	Result.Exponent = Exponent + Other.Exponent;
	Result.Normalize();
	return Result;
}

FUWBigNumber FUWBigNumber::operator/(const FUWBigNumber& Other) const
{
	if (Other.Mantissa == 0.0)
	{
		// Division by zero is undefined; return zero so client code doesn't crash.
		return FUWBigNumber::Zero();
	}
	if (Mantissa == 0.0)
	{
		return FUWBigNumber::Zero();
	}
	FUWBigNumber Result;
	Result.Mantissa = Mantissa / Other.Mantissa;
	Result.Exponent = Exponent - Other.Exponent;
	Result.Normalize();
	return Result;
}

bool FUWBigNumber::operator==(const FUWBigNumber& Other) const
{
	return Compare(Other) == 0;
}

bool FUWBigNumber::operator<(const FUWBigNumber& Other) const
{
	return Compare(Other) < 0;
}

int32 FUWBigNumber::Compare(const FUWBigNumber& Other) const
{
	using namespace UWBigNumberInternal;

	// Sign-based fast path: zero, mixed-sign, and same-sign-with-different-exponent.
	const bool ALeftZero = Mantissa == 0.0;
	const bool BRightZero = Other.Mantissa == 0.0;
	if (ALeftZero && BRightZero) return 0;
	if (ALeftZero) return Other.Mantissa > 0.0 ? -1 : 1;
	if (BRightZero) return Mantissa > 0.0 ? 1 : -1;

	const bool ANeg = Mantissa < 0.0;
	const bool BNeg = Other.Mantissa < 0.0;
	if (ANeg && !BNeg) return -1;
	if (!ANeg && BNeg) return 1;

	const int32 SignFlip = ANeg ? -1 : 1;

	if (Exponent != Other.Exponent)
	{
		return (Exponent > Other.Exponent ? 1 : -1) * SignFlip;
	}

	// Same exponent — compare mantissas with a small relative tolerance to
	// suppress drift from chained arithmetic.
	const double Diff = Mantissa - Other.Mantissa;
	const double Scale = FMath::Max(FMath::Abs(Mantissa), FMath::Abs(Other.Mantissa));
	if (FMath::Abs(Diff) <= EqualityTolerance * Scale)
	{
		return 0;
	}
	return Diff < 0.0 ? -1 : 1;
}

bool FUWBigNumber::Serialize(FArchive& Ar)
{
	Ar << Mantissa;
	Ar << Exponent;
	return true;
}
