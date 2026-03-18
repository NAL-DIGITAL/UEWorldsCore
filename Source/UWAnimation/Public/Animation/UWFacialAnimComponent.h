// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Animation/UWAnimationTypes.h"
#include "UWFacialAnimComponent.generated.h"

class UUWNNEInferenceComponent;
class USkeletalMeshComponent;

/**
 * Number of ARKit blendshapes driven by the facial model.
 */
inline constexpr int32 UW_ARKIT_BLENDSHAPE_COUNT = 52;

/**
 * UUWFacialAnimComponent — drives facial animation via ONNX model inference.
 *
 * Designed for Express4D / Audio2Face-3D style pipelines:
 * - Audio features or emotion vectors are fed as input
 * - NNE inference produces 52 ARKit blendshape weights
 * - Weights are smoothly blended and applied as morph targets
 *
 * Requires a dedicated UUWNNEInferenceComponent for the facial model
 * (separate from any body animation inference component).
 *
 * Per-tick pipeline:
 * 1. Build input from audio features or emotion vector
 * 2. Run inference at configured InferenceRate
 * 3. Parse 52 output floats into morph target weights
 * 4. Smooth-blend current weights toward target weights
 * 5. Apply to mesh via SetMorphTarget()
 */
UCLASS(ClassGroup = "UW|Animation", meta = (BlueprintSpawnableComponent))
class UWANIMATION_API UUWFacialAnimComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWFacialAnimComponent();

	// ===== References =====

	/** Dedicated NNE inference component for facial model (must be on same actor) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Facial")
	TObjectPtr<UUWNNEInferenceComponent> FacialInferenceComp;

	/** Skeletal mesh to apply morph targets to */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Facial")
	TObjectPtr<USkeletalMeshComponent> MeshComp;

	// ===== Configuration =====

	/** ONNX model config for the facial inference model */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Facial")
	FUWMLModelConfig FacialModelConfig;

	/** Inference FPS — how many times per second to run the facial model */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Facial", meta = (ClampMin = 1.0, ClampMax = 120.0))
	float InferenceRate = 30.0f;

	/** Smoothing speed for blendshape transitions (higher = faster snap) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Facial", meta = (ClampMin = 0.1, ClampMax = 60.0))
	float BlendSpeed = 10.0f;

	/** If true, emotion state is appended to the input as conditioning */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Facial")
	bool bUseEmotionInput = true;

	// ===== Input API =====

	/** Set audio features for audio-driven facial animation */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation|Facial")
	void SetAudioInput(const TArray<float>& AudioFeatures);

	/** Set emotion vector for emotion-driven facial animation */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation|Facial")
	void SetEmotionInput(const TArray<float>& EmotionVector);

	// ===== Output API =====

	/** Get current 52 blendshape weights (smoothed) */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|Facial")
	const TArray<float>& GetCurrentBlendshapes() const { return CurrentWeights; }

	/** Get the static array of 52 ARKit blendshape names */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|Facial")
	static const TArray<FName>& GetARKitBlendshapeNames();

	// ===== State =====

	/** Is the facial model initialized and running? */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|Facial")
	bool IsFacialModelActive() const { return bModelActive; }

	// ===== 52 ARKit Blendshape Names =====

	static const FName ARKitBlendshapeNames[UW_ARKIT_BLENDSHAPE_COUNT];

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Build the input tensor from audio features and/or emotion vector */
	void BuildInputTensor(TArray<float>& OutInput) const;

	/** Parse inference output into target blendshape weights */
	void ParseInferenceOutput(const TArray<float>& OutputData);

	/** Smooth-blend current weights toward target weights */
	void BlendWeights(float DeltaTime);

	/** Apply current weights to the skeletal mesh as morph targets */
	void ApplyMorphTargets();

	/** Initialize the facial inference model */
	bool InitializeFacialModel();

	// Input data
	TArray<float> AudioFeatureBuffer;
	TArray<float> EmotionVectorBuffer;

	// Blendshape weights
	TArray<float> CurrentWeights;
	TArray<float> TargetWeights;

	// Timing
	float TimeSinceLastInference = 0.0f;

	bool bModelActive = false;
};
