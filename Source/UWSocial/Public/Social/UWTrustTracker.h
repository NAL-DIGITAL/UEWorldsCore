// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWTrustTracker.generated.h"

/** Trust level tiers */
UENUM(BlueprintType)
enum class EUWTrustLevel : uint8
{
	Untrusted  UMETA(DisplayName = "Untrusted"),
	New        UMETA(DisplayName = "New"),
	Regular    UMETA(DisplayName = "Regular"),
	Trusted    UMETA(DisplayName = "Trusted"),
	Veteran    UMETA(DisplayName = "Veteran")
};

/**
 * Trust factor components that contribute to overall trust score.
 */
USTRUCT(BlueprintType)
struct UWSOCIAL_API FUWTrustFactors
{
	GENERATED_BODY()

	/** Account age factor (0.0 - 1.0) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Trust", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AccountAge = 0.0f;

	/** Play time factor (0.0 - 1.0) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Trust", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PlayTime = 0.0f;

	/** Report history factor (1.0 = no reports, lower = more reports) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Trust", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ReportHistory = 1.0f;

	/** Community contribution factor (helpful reports, positive feedback) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Trust", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CommunityContribution = 0.0f;

	/** Moderation history factor (1.0 = clean, lower = past actions) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Trust", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ModerationHistory = 1.0f;
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnTrustLevelChanged, EUWTrustLevel, OldLevel, EUWTrustLevel, NewLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnTrustScoreChanged, float, NewScore);

/**
 * UWTrustTracker - Tracks a player's trust score and level.
 * Trust affects what social features are available (e.g., chat in new worlds,
 * voice chat access, report weight, etc.).
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWSOCIAL_API UUWTrustTracker : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWTrustTracker();

	// ========== Public API ==========

	/** Get the current trust score (0.0 - 100.0) */
	UFUNCTION(BlueprintPure, Category = "UW Social|Trust")
	float GetTrustScore() const;

	/** Get the current trust level tier */
	UFUNCTION(BlueprintPure, Category = "UW Social|Trust")
	EUWTrustLevel GetTrustLevel() const;

	/** Get detailed trust factors */
	UFUNCTION(BlueprintPure, Category = "UW Social|Trust")
	FUWTrustFactors GetTrustFactors() const;

	/** Update trust factors (typically called by server/backend) */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Trust")
	void UpdateTrustFactors(const FUWTrustFactors& NewFactors);

	/** Apply a trust score modifier (positive or negative) */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Trust")
	void ModifyTrustScore(float Delta, const FString& Reason);

	/** Check if the player has at least a certain trust level */
	UFUNCTION(BlueprintPure, Category = "UW Social|Trust")
	bool HasMinimumTrust(EUWTrustLevel MinLevel) const;

	/** Reset trust to default (new player) state */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Trust")
	void ResetTrust();

	// ========== Trust Rank (Integer 0-10) ==========

	/** Get the trust rank (0-10) for this player. Derived from trust score (0-100). */
	UFUNCTION(BlueprintPure, Category = "UW Social|Trust")
	int32 GetTrustRank() const;

	/** Check if this player meets a minimum trust rank requirement */
	UFUNCTION(BlueprintPure, Category = "UW Social|Trust")
	bool MeetsTrustRequirement(int32 RequiredRank) const;

	/** Set trust rank directly (server only). Overrides the computed rank via ManualModifier. */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Trust")
	void SetTrustRank(int32 NewRank);

	/** Increase trust rank for positive behavior. Adjusts the underlying score by +10 per rank point. */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Trust")
	void IncreaseTrust(int32 Amount = 1);

	/** Decrease trust rank for griefing/reports. Adjusts the underlying score by -10 per rank point. */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Trust")
	void DecreaseTrust(int32 Amount = 1);

	/** Convert a trust score (0-100) to an integer rank (0-10). */
	UFUNCTION(BlueprintPure, Category = "UW Social|Trust")
	static int32 ScoreToRank(float Score);

	// ========== Configuration ==========

	/** Weight for each trust factor in computing the overall score */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social|Trust")
	float AccountAgeWeight = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social|Trust")
	float PlayTimeWeight = 0.20f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social|Trust")
	float ReportHistoryWeight = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social|Trust")
	float CommunityContributionWeight = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social|Trust")
	float ModerationHistoryWeight = 0.25f;

	/** Trust score thresholds for each level */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social|Trust")
	float NewThreshold = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social|Trust")
	float RegularThreshold = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social|Trust")
	float TrustedThreshold = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social|Trust")
	float VeteranThreshold = 85.0f;

	// ========== Events ==========

	/** Fired when trust level changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Trust|Events")
	FUWOnTrustLevelChanged OnTrustLevelChanged;

	/** Fired when trust score changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Trust|Events")
	FUWOnTrustScoreChanged OnTrustScoreChanged;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Current trust factors */
	UPROPERTY(Replicated)
	FUWTrustFactors TrustFactors;

	/** Manual trust score modifier (bonuses/penalties) */
	UPROPERTY(Replicated)
	float ManualModifier = 0.0f;

	/** Cached trust score */
	float CachedTrustScore = 0.0f;

	/** Cached trust level */
	EUWTrustLevel CachedTrustLevel = EUWTrustLevel::New;

	/** Recalculate trust score from factors and modifiers */
	void RecalculateScore();

	/** Map a trust score to a trust level */
	EUWTrustLevel ScoreToLevel(float Score) const;
};
