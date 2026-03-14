// Copyright NALWorlds Team. All Rights Reserved.

#include "Social/UWTrustTracker.h"
#include "UEWorldsGameplay.h"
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
