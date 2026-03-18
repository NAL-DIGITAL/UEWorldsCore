// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "UWMLAnimTestActor.generated.h"

class UUWNNEInferenceComponent;
class UUWAnimMLController;
class UUWFacialAnimComponent;
class UUWAnimationDebugComponent;
class UUWAnimationStyleComponent;

/**
 * Test actor for ML animation models.
 * Drop into any level, set the ONNX model path, and hit Play to test inference.
 * All debug visualization is enabled by default.
 *
 * Components created automatically:
 *   - BodyInferenceComp   (UUWNNEInferenceComponent) — body ONNX model
 *   - FacialInferenceComp (UUWNNEInferenceComponent) — facial ONNX model (separate)
 *   - MLControllerComp    (UUWAnimMLController)      — orchestrates per-frame body inference
 *   - FacialComp          (UUWFacialAnimComponent)   — drives morph-target facial animation
 *   - DebugComp           (UUWAnimationDebugComponent) — debug visualization
 *   - StyleComp           (UUWAnimationStyleComponent) — style conditioning
 */
UCLASS(Blueprintable, meta = (DisplayName = "ML Animation Test Actor"))
class UWANIMATION_API AUWMLAnimTestActor : public ACharacter
{
	GENERATED_BODY()

public:
	AUWMLAnimTestActor();

	// --- Quick Setup (edit in Details panel) ---

	/** Path to body ONNX model file (absolute or relative to Content/) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ML Test|Body Model")
	FString BodyOnnxPath;

	/** Path to facial ONNX model file */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ML Test|Facial Model")
	FString FacialOnnxPath;

	/** Which NNE runtime to use (NNERuntimeORTCpu, NNERuntimeORTDml for GPU) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ML Test|Runtime")
	FString NNERuntimeName = TEXT("NNERuntimeORTCpu");

	/** Enable body ML inference */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ML Test|Toggles")
	bool bEnableBodyML = true;

	/** Enable facial ML inference */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ML Test|Toggles")
	bool bEnableFacialML = false;

	/** Use async (double-buffered) inference */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ML Test|Runtime")
	bool bAsyncInference = true;

	/** Style index for CAMDM-style models (0-99 for 100STYLE) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ML Test|Conditioning", meta = (ClampMin = "0", ClampMax = "99"))
	int32 StyleIndex = 0;

	/** Auto-cycle through styles for visual comparison */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ML Test|Conditioning")
	bool bAutoCycleStyles = false;

	/** Seconds per style when auto-cycling */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ML Test|Conditioning", meta = (ClampMin = "0.5", ClampMax = "30.0", EditCondition = "bAutoCycleStyles"))
	float StyleCyclePeriod = 3.0f;

	// --- Test Audio Input (for facial) ---

	/** Generate sine wave test audio input (for testing facial model without real audio) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ML Test|Facial Test")
	bool bGenerateTestAudio = false;

	/** Sine wave frequency for test audio */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ML Test|Facial Test", meta = (ClampMin = "100.0", ClampMax = "2000.0", EditCondition = "bGenerateTestAudio"))
	float TestAudioFrequency = 440.0f;

	// --- Runtime Info (read-only in Details) ---

	/** Last body inference time in milliseconds */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ML Test|Status")
	float LastBodyInferenceTimeMs = 0.0f;

	/** Whether body model is loaded and ready */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ML Test|Status")
	bool bBodyModelReady = false;

	/** Whether facial model is loaded and ready */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ML Test|Status")
	bool bFacialModelReady = false;

	/** Total body inferences run since BeginPlay */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ML Test|Status")
	int64 TotalBodyInferences = 0;

	// --- Blueprint Callable ---

	/** Reload the body model (call after changing BodyOnnxPath at runtime) */
	UFUNCTION(BlueprintCallable, Category = "ML Test")
	void ReloadBodyModel();

	/** Reload the facial model */
	UFUNCTION(BlueprintCallable, Category = "ML Test")
	void ReloadFacialModel();

	/** Send a test input vector and log the output (for debugging model I/O) */
	UFUNCTION(BlueprintCallable, Category = "ML Test")
	void RunTestInference();

	/** Log body model tensor info to Output Log */
	UFUNCTION(BlueprintCallable, Category = "ML Test")
	void LogModelDetails();

	/** Set style index at runtime */
	UFUNCTION(BlueprintCallable, Category = "ML Test")
	void SetTestStyleIndex(int32 NewIndex);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// --- Components (auto-created) ---

	/** NNE inference for body ONNX model */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UUWNNEInferenceComponent> BodyInferenceComp;

	/** Dedicated NNE inference for facial ONNX model (separate from body) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UUWNNEInferenceComponent> FacialInferenceComp;

	/** Orchestrates per-frame ML inference (pose extraction, LOD, interval) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UUWAnimMLController> MLControllerComp;

	/** Drives facial morph targets from ONNX output */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UUWFacialAnimComponent> FacialComp;

	/** Debug visualization (style bars, ML status, bone overlays) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UUWAnimationDebugComponent> DebugComp;

	/** Animation style conditioning */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UUWAnimationStyleComponent> StyleComp;

private:
	void InitializeBodyModel();
	void InitializeFacialModel();
	void UpdateStyleCycle(float DeltaTime);
	void GenerateTestAudioInput();

	float StyleCycleTimer = 0.0f;
};
