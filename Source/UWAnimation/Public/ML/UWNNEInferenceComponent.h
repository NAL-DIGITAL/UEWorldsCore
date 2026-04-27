// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Animation/UWAnimationTypes.h"
#include "ML/UWAnimOnnxModel.h"
#include "UWNNEInferenceComponent.generated.h"

/**
 * UUWNNEInferenceComponent — wraps FUWAnimOnnxModel for per-actor ML inference.
 *
 * Provides a simple interface for loading ONNX models via NNE and running
 * inference to generate animation data. Supports async double-buffering
 * to avoid blocking the game thread.
 *
 * Usage:
 * 1. Set ModelConfig with ONNX model path/asset and runtime settings
 * 2. Call InitializeModel() (typically in BeginPlay or on demand)
 * 3. Each frame: SetInputData() with current pose/state, call RunInference()
 * 4. Read output via GetOutputData() — returns previous frame's result
 *    when async mode is active (one frame latency)
 */
UCLASS(ClassGroup = "UW|Animation", meta = (BlueprintSpawnableComponent))
class UWANIMATION_API UUWNNEInferenceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWNNEInferenceComponent();

	// ===== Configuration =====

	/** ML model configuration */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|ML")
	FUWMLModelConfig ModelConfig;

	// ===== Lifecycle =====

	/** Initialize the NNE model. Call once before inference. Returns true if model loaded. */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation|ML")
	bool InitializeModel();

	/** Release the NNE model and free resources. */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation|ML")
	void ReleaseModel();

	/** Is model loaded and ready for inference? */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|ML")
	bool IsModelReady() const { return bModelReady; }

	// ===== Inference =====

	/**
	 * Set input tensor data for next inference.
	 * @param InputData Raw float array (pose + conditioning)
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation|ML")
	void SetInputData(const TArray<float>& InputData);

	/**
	 * Run inference. In async mode, dispatches to background task.
	 * In sync mode, blocks until complete.
	 * @return true if inference was dispatched/completed successfully
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation|ML")
	bool RunInference();

	/**
	 * Get output tensor data from last completed inference.
	 * In async mode, this returns the PREVIOUS frame's result.
	 * @return Raw float array of model output (joint rotations/positions)
	 */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|ML")
	const TArray<float>& GetOutputData() const;

	/** Is an async inference currently in flight? */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|ML")
	bool IsInferenceInProgress() const { return bInferenceInProgress.Load(); }

	// ===== Stats =====

	/** Last inference duration in milliseconds */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Animation|ML|Stats")
	float LastInferenceTimeMs = 0.0f;

	/** Total inferences run */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Animation|ML|Stats")
	int64 TotalInferenceCount = 0;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool RunInferenceSync();
	bool RunInferenceAsync();

	TSharedPtr<FUWAnimOnnxModel> OnnxModel;

	// Double-buffer for async inference output
	TArray<float> OutputBufferA;
	TArray<float> OutputBufferB;
	TAtomic<int32> ActiveOutputBuffer{0}; // 0 = A is readable, B is writable

	// Input is protected by mutex (written from game thread, copied under lock for async)
	TArray<float> InputBuffer;
	FCriticalSection InferenceMutex;

	// Model access lock — guards ALL OnnxModel operations (sync + async paths)
	FCriticalSection ModelAccessMutex;

	bool bModelReady = false;
	TAtomic<bool> bInferenceInProgress{false};
};
