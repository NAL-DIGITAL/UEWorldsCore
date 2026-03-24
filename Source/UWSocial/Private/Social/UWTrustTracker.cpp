// Copyright NALWorlds Team. All Rights Reserved.

#include "Social/UWTrustTracker.h"
#include "UWSocial.h"
#include "Net/UnrealNetwork.h"

UUWTrustTracker::UUWTrustTracker()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWTrustTracker::BeginPlay()
{
	Super::BeginPlay();
	RecalculateScore();
}

void UUWTrustTracker::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWTrustTracker, TrustFactors);
	DOREPLIFETIME(UUWTrustTracker, ManualModifier);
}

// ========================================================================
// Public API
// ========================================================================

float UUWTrustTracker::GetTrustScore() const
{
	return CachedTrustScore;
}

EUWTrustLevel UUWTrustTracker::GetTrustLevel() const
{
	return CachedTrustLevel;
}

FUWTrustFactors UUWTrustTracker::GetTrustFactors() const
{
	return TrustFactors;
}

void UUWTrustTracker::UpdateTrustFactors(const FUWTrustFactors& NewFactors)
{
	TrustFactors = NewFactors;
	RecalculateScore();
}

void UUWTrustTracker::ModifyTrustScore(float Delta, const FString& Reason)
{
	ManualModifier += Delta;
	RecalculateScore();

	UE_LOG(LogUWSocial, Log, TEXT("Trust score modified by %.1f: %s (new score: %.1f)"), Delta, *Reason, CachedTrustScore);
}

bool UUWTrustTracker::HasMinimumTrust(EUWTrustLevel MinLevel) const
{
	return static_cast<uint8>(CachedTrustLevel) >= static_cast<uint8>(MinLevel);
}

void UUWTrustTracker::ResetTrust()
{
	TrustFactors = FUWTrustFactors();
	ManualModifier = 0.0f;
	RecalculateScore();

	UE_LOG(LogUWSocial, Log, TEXT("Trust reset to default"));
}

// ========================================================================
// Trust Rank (Integer 0-10)
// ========================================================================

int32 UUWTrustTracker::ScoreToRank(float Score)
{
	// Linear mapping: score 0-100 → rank 0-10
	return FMath::Clamp(FMath::FloorToInt32(Score / 10.0f), 0, 10);
}

int32 UUWTrustTracker::GetTrustRank() const
{
	return ScoreToRank(CachedTrustScore);
}

bool UUWTrustTracker::MeetsTrustRequirement(int32 RequiredRank) const
{
	return GetTrustRank() >= RequiredRank;
}

void UUWTrustTracker::SetTrustRank(int32 NewRank)
{
	const int32 ClampedRank = FMath::Clamp(NewRank, 0, 10);
	// Target score = rank * 10 (midpoint of the rank's range)
	const float TargetScore = static_cast<float>(ClampedRank) * 10.0f;
	// Compute what manual modifier is needed to reach the target score
	const float WeightedScore =
		(TrustFactors.AccountAge * AccountAgeWeight +
		 TrustFactors.PlayTime * PlayTimeWeight +
		 TrustFactors.ReportHistory * ReportHistoryWeight +
		 TrustFactors.CommunityContribution * CommunityContributionWeight +
		 TrustFactors.ModerationHistory * ModerationHistoryWeight) * 100.0f;
	ManualModifier = TargetScore - WeightedScore;
	RecalculateScore();

	UE_LOG(LogUWSocial, Log, TEXT("Trust rank set to %d (score: %.1f)"), ClampedRank, CachedTrustScore);
}

void UUWTrustTracker::IncreaseTrust(int32 Amount)
{
	if (Amount <= 0)
	{
		return;
	}
	// Each rank point = 10 score points
	ModifyTrustScore(static_cast<float>(Amount) * 10.0f, FString::Printf(TEXT("Trust increased by %d rank(s)"), Amount));
}

void UUWTrustTracker::DecreaseTrust(int32 Amount)
{
	if (Amount <= 0)
	{
		return;
	}
	ModifyTrustScore(static_cast<float>(Amount) * -10.0f, FString::Printf(TEXT("Trust decreased by %d rank(s)"), Amount));
}

// ========================================================================
// Internal
// ========================================================================

void UUWTrustTracker::RecalculateScore()
{
	const EUWTrustLevel OldLevel = CachedTrustLevel;

	// Weighted sum of factors, scaled to 0-100
	float WeightedScore =
		TrustFactors.AccountAge * AccountAgeWeight +
		TrustFactors.PlayTime * PlayTimeWeight +
		TrustFactors.ReportHistory * ReportHistoryWeight +
		TrustFactors.CommunityContribution * CommunityContributionWeight +
		TrustFactors.ModerationHistory * ModerationHistoryWeight;

	// Scale from 0.0-1.0 to 0-100
	WeightedScore *= 100.0f;

	// Apply manual modifier
	CachedTrustScore = FMath::Clamp(WeightedScore + ManualModifier, 0.0f, 100.0f);
	CachedTrustLevel = ScoreToLevel(CachedTrustScore);

	OnTrustScoreChanged.Broadcast(CachedTrustScore);

	if (OldLevel != CachedTrustLevel)
	{
		OnTrustLevelChanged.Broadcast(OldLevel, CachedTrustLevel);
		UE_LOG(LogUWSocial, Log, TEXT("Trust level changed from %d to %d (score: %.1f)"),
			static_cast<int32>(OldLevel), static_cast<int32>(CachedTrustLevel), CachedTrustScore);
	}
}

EUWTrustLevel UUWTrustTracker::ScoreToLevel(float Score) const
{
	if (Score >= VeteranThreshold)
	{
		return EUWTrustLevel::Veteran;
	}
	if (Score >= TrustedThreshold)
	{
		return EUWTrustLevel::Trusted;
	}
	if (Score >= RegularThreshold)
	{
		return EUWTrustLevel::Regular;
	}
	if (Score >= NewThreshold)
	{
		return EUWTrustLevel::New;
	}
	return EUWTrustLevel::Untrusted;
}
