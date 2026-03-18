// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Animation/UWAnimationTypes.h"
#include "UWAnimationStyleData.generated.h"

/**
 * UUWAnimationStyleData — data asset defining personality → animation style rules.
 *
 * Create instances in the editor for different NPC archetypes.
 * The AnimationStyleComponent evaluates these rules each interval
 * and selects the highest-priority match.
 *
 * Example archetypes:
 * - DA_AnimStyle_Guard: high Assertiveness + Discipline → Military style
 * - DA_AnimStyle_Merchant: high Warmth → Happy/Confident style
 * - DA_AnimStyle_Thief: high RiskTolerance + low Morality → Sneaky style
 */
UCLASS(BlueprintType)
class UWANIMATION_API UUWAnimationStyleData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Ordered list of style rules. Higher priority rules override lower ones. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Style")
	TArray<FUWAnimationStyleRule> StyleRules;

	/** Default style when no rules match */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Style")
	FUWAnimationStyleParams DefaultStyle;

	/** Whether to auto-compute base style from personality (before rule evaluation) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Style")
	bool bUsePersonalityAutoMapping = true;
};
