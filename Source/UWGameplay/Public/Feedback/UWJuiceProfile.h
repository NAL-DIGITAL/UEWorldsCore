// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Feedback/UWFeedbackTypes.h"
#include "UWJuiceProfile.generated.h"

/**
 * UUWJuiceProfile — designer-authored DataAsset that maps gameplay events to feedback effects.
 *
 * Create instances in the editor (right-click → Data Asset → UWJuiceProfile) and assign
 * to the FeedbackSubsystem via SetProfile(). Each game mode can use a different profile
 * for distinct juice intensity.
 *
 * Rules are evaluated hierarchically: a rule for UW.Event.Combat will also match
 * UW.Event.Combat.Kill if no more specific rule exists.
 */
UCLASS(BlueprintType)
class UWGAMEPLAY_API UUWJuiceProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	/** Human-readable name for editor identification. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Feedback|Profile")
	FName ProfileName;

	/** All feedback rules in this profile. Evaluated top-to-bottom; first match wins per tag. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Feedback|Profile")
	TArray<FUWFeedbackRule> Rules;

	/** Global multiplier applied to all effect intensities (0 = silent, 1 = normal, 2 = heavy). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Feedback|Profile", meta = (ClampMin = "0.0", ClampMax = "5.0"))
	float GlobalIntensityMultiplier = 1.0f;

	/** Whether this profile is active. Disabled profiles return no rules. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Feedback|Profile")
	bool bEnabled = true;

	/**
	 * Get all rules whose TriggerTag matches the given tag (exact or hierarchical parent).
	 * Returns empty if profile is disabled.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Feedback|Profile")
	TArray<FUWFeedbackRule> GetRulesForTag(FGameplayTag EventTag) const;

	/**
	 * Find the first rule whose TriggerTag matches the given tag.
	 * Returns nullptr if no match or profile is disabled.
	 */
	const FUWFeedbackRule* FindRule(FGameplayTag EventTag) const;

	// UPrimaryDataAsset interface
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
