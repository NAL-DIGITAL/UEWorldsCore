// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Misc/DataValidation.h"
#include "Season/UWSeasonTypes.h"
#include "UWSeasonPassConfig.generated.h"

/**
 * UWSeasonPassConfig - Data asset that defines a complete season pass.
 *
 * Designers create these in the editor, then register them at runtime
 * via UUWSeasonPassSubsystem::RegisterSeason().
 */
UCLASS(BlueprintType)
class UWPROGRESSION_API UUWSeasonPassConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** The full season definition stored in this asset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Config")
	FUWSeasonDefinition Season;

	// ========== Asset Info ==========

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("UWSeasonPass"), GetFName());
	}

	// ========== Validation ==========

#if WITH_EDITOR
	/**
	 * Validate the season configuration in the editor.
	 * Checks for: valid dates, no tier gaps, XP values, reward integrity.
	 */
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override
	{
		EDataValidationResult Result = Super::IsDataValid(Context);

		// SeasonID must be set
		if (Season.SeasonID.IsNone())
		{
			Context.AddError(FText::FromString(TEXT("SeasonID must not be None.")));
			Result = EDataValidationResult::Invalid;
		}

		// Dates must be valid
		if (Season.EndDate <= Season.StartDate)
		{
			Context.AddError(FText::FromString(TEXT("EndDate must be after StartDate.")));
			Result = EDataValidationResult::Invalid;
		}

		// MaxTier sanity
		if (Season.MaxTier < 1)
		{
			Context.AddError(FText::FromString(TEXT("MaxTier must be at least 1.")));
			Result = EDataValidationResult::Invalid;
		}

		// XPPerTier sanity
		if (Season.XPPerTier < 1)
		{
			Context.AddError(FText::FromString(TEXT("XPPerTier must be at least 1.")));
			Result = EDataValidationResult::Invalid;
		}

		// Check free rewards for tier range
		for (const FUWSeasonReward& Reward : Season.FreeRewards)
		{
			if (Reward.Tier < 1 || Reward.Tier > Season.MaxTier)
			{
				Context.AddWarning(FText::FromString(
					FString::Printf(TEXT("Free reward '%s' has tier %d outside range [1, %d]."),
						*Reward.DisplayName.ToString(), Reward.Tier, Season.MaxTier)));
			}
		}

		// Check premium rewards for tier range
		for (const FUWSeasonReward& Reward : Season.PremiumRewards)
		{
			if (Reward.Tier < 1 || Reward.Tier > Season.MaxTier)
			{
				Context.AddWarning(FText::FromString(
					FString::Printf(TEXT("Premium reward '%s' has tier %d outside range [1, %d]."),
						*Reward.DisplayName.ToString(), Reward.Tier, Season.MaxTier)));
			}
		}

		// Check challenges have valid IDs
		TSet<FName> SeenChallengeIDs;
		for (const FUWSeasonChallenge& Challenge : Season.Challenges)
		{
			if (Challenge.ChallengeID.IsNone())
			{
				Context.AddError(FText::FromString(TEXT("A challenge has an empty ChallengeID.")));
				Result = EDataValidationResult::Invalid;
			}
			else if (SeenChallengeIDs.Contains(Challenge.ChallengeID))
			{
				Context.AddError(FText::FromString(
					FString::Printf(TEXT("Duplicate ChallengeID: %s"), *Challenge.ChallengeID.ToString())));
				Result = EDataValidationResult::Invalid;
			}
			else
			{
				SeenChallengeIDs.Add(Challenge.ChallengeID);
			}

			if (Challenge.RequiredCount < 1)
			{
				Context.AddWarning(FText::FromString(
					FString::Printf(TEXT("Challenge '%s' has RequiredCount < 1."),
						*Challenge.ChallengeID.ToString())));
			}
		}

		// Check for tier gaps in free rewards (warning only)
		{
			TSet<int32> FreeTiers;
			for (const FUWSeasonReward& R : Season.FreeRewards)
			{
				FreeTiers.Add(R.Tier);
			}
			int32 MissingCount = 0;
			for (int32 T = 1; T <= Season.MaxTier; T++)
			{
				if (!FreeTiers.Contains(T))
				{
					MissingCount++;
				}
			}
			if (MissingCount > 0)
			{
				Context.AddWarning(FText::FromString(
					FString::Printf(TEXT("%d free reward tier(s) have no rewards assigned."), MissingCount)));
			}
		}

		return Result;
	}
#endif // WITH_EDITOR
};
