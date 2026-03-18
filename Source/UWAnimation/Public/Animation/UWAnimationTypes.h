// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWAnimationTypes.generated.h"

/**
 * FUWAnimationStyleParams — parameters that drive animation style.
 *
 * These float values are computed from personality + emotion state
 * and fed to Motion Matching (as feature weights) or ML models
 * (as conditioning vectors).
 */
USTRUCT(BlueprintType)
struct UWANIMATION_API FUWAnimationStyleParams
{
	GENERATED_BODY()

	/** Current style tag (e.g., UW.Anim.Style.Confident) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Animation")
	FGameplayTag ActiveStyleTag;

	/** Movement energy: 0=lethargic, 1=hyperactive. Affects step size, arm swing amplitude. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Animation", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Energy = 0.5f;

	/** Posture openness: 0=hunched/closed, 1=upright/open. Affects spine curvature, shoulder width. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Animation", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Openness = 0.5f;

	/** Movement tension: 0=relaxed/fluid, 1=tense/rigid. Affects joint stiffness, head bob. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Animation", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Tension = 0.5f;

	/** Pace variation: 0=regular/mechanical, 1=irregular/organic. Affects step timing variance. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Animation", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Irregularity = 0.2f;

	/** Weight/heaviness: 0=light/floaty, 1=heavy/grounded. Affects ground impact, knee bend. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Animation", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Weight = 0.5f;

	/** Pack into flat float array for ML model input conditioning. */
	TArray<float> ToConditioningVector() const
	{
		return { Energy, Openness, Tension, Irregularity, Weight };
	}
};

/**
 * FUWAnimationStyleRule — maps a personality/emotion condition to style params.
 *
 * The style system evaluates all rules and blends the best match.
 * Priority resolves ties (higher = takes precedence).
 */
USTRUCT(BlueprintType)
struct UWANIMATION_API FUWAnimationStyleRule
{
	GENERATED_BODY()

	/** Style tag this rule produces (e.g., UW.Anim.Style.Nervous) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation")
	FGameplayTag StyleTag;

	/** Style parameters when this rule is active */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation")
	FUWAnimationStyleParams Params;

	/** Priority (higher wins). Emotion-driven rules should be > personality base. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation")
	int32 Priority = 0;

	// --- Personality conditions (all must match if set) ---

	/** Personality spectrum tag to check (empty = no personality condition) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Condition")
	FGameplayTag PersonalitySpectrum;

	/** Minimum spectrum value for this rule to activate */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Condition", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float MinSpectrumValue = 0.0f;

	/** Maximum spectrum value for this rule to activate */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Condition", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float MaxSpectrumValue = 1.0f;

	// --- Emotion conditions ---

	/** Emotion tag to check (empty = no emotion condition) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Condition")
	FGameplayTag EmotionTag;

	/** Minimum emotion intensity for this rule */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Condition", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float MinEmotionIntensity = 0.0f;
};

/**
 * EUWAnimationSourceType — which system generated this animation.
 */
UENUM(BlueprintType)
enum class EUWAnimationSourceType : uint8
{
	MotionMatching   UMETA(DisplayName = "Motion Matching (database)"),
	MLStreaming      UMETA(DisplayName = "ML Streaming (per-frame ONNX)"),
	MLGenerated      UMETA(DisplayName = "ML Generated (cached clip)"),
	Montage          UMETA(DisplayName = "Montage (pre-authored)")
};

/**
 * FUWMLModelConfig — configuration for an ML animation model.
 */
USTRUCT(BlueprintType)
struct UWANIMATION_API FUWMLModelConfig
{
	GENERATED_BODY()

	/** ONNX model data asset (imported .onnx file) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|ML")
	TSoftObjectPtr<UObject> ModelDataAsset; // UNNEModelData

	/** Path to ONNX file on disk (alternative to asset). Takes priority if set. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|ML")
	FString OnnxFilePath;

	/** Runtime name (e.g., "NNERuntimeORTCpu" or "NNERuntimeORTDml") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|ML")
	FString NNERuntimeName = TEXT("NNERuntimeORTCpu");

	/** Total number of input features (pose + conditioning). 0 = auto from model. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|ML")
	int32 NumInputFeatures = 0;

	/** Number of input joints the model expects */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|ML")
	int32 NumInputJoints = 22;

	/** Number of output joints the model produces */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|ML")
	int32 NumOutputJoints = 22;

	/** Conditioning vector dimension (style params) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|ML")
	int32 ConditioningDim = 5;

	/** Whether to use GPU inference (DirectML) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|ML")
	bool bUseGPU = false;

	/** Whether to run inference async with double-buffering */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|ML")
	bool bAsyncInference = true;
};
