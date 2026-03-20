// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Curves/CurveFloat.h"
#include "Core/UWContentPool.h"
#include "UWPacingCurve.generated.h"

/**
 * Data asset defining intensity pacing over normalized progress.
 * Used with UUWContentSelector to pick content matching desired intensity at each step.
 */
UCLASS(BlueprintType)
class UEWORLDSCORE_API UUWPacingCurve : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Intensity curve: X = normalized progress [0,1], Y = desired intensity [0,1]. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pacing")
	FRuntimeFloatCurve IntensityCurve;

	/** How far actual intensity can deviate from desired (0 = exact match, 0.5 = anything). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pacing",
		meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float Tolerance = 0.15f;

	/** Select content matching pacing at a given progress point.
	 *  Entries closer to desired intensity are weighted higher. */
	UFUNCTION(BlueprintCallable, Category = "UW Content")
	static FUWContentEntry SelectForProgress(
		const UUWContentPool* Pool,
		const FGameplayTagContainer& RequiredTags,
		const UUWPacingCurve* Curve,
		float Progress);
};
