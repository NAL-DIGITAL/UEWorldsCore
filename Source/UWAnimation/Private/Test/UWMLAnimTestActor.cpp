// Copyright NALWorlds Team. All Rights Reserved.

#include "Test/UWMLAnimTestActor.h"
#include "ML/UWNNEInferenceComponent.h"
#include "Animation/UWAnimMLController.h"
#include "Animation/UWFacialAnimComponent.h"
#include "Animation/UWAnimationDebugComponent.h"
#include "Animation/UWAnimationStyleComponent.h"
#include "Animation/UWAnimationTypes.h"
#include "UWAnimationModule.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWMLTest, Log, All);

AUWMLAnimTestActor::AUWMLAnimTestActor()
{
	PrimaryActorTick.bCanEverTick = true;

	// Body inference component (NNE model wrapper)
	BodyInferenceComp = CreateDefaultSubobject<UUWNNEInferenceComponent>(TEXT("BodyInference"));

	// Separate facial inference component (facial model needs its own NNE instance)
	FacialInferenceComp = CreateDefaultSubobject<UUWNNEInferenceComponent>(TEXT("FacialInference"));

	// ML controller orchestrates per-frame body inference
	// It auto-finds sibling UUWNNEInferenceComponent and UUWAnimationStyleComponent
	MLControllerComp = CreateDefaultSubobject<UUWAnimMLController>(TEXT("MLController"));
	// Disable auto-init so we can configure ModelConfig before initialization
	MLControllerComp->bAutoInitialize = false;

	// Facial animation drives morph targets from the facial inference output
	FacialComp = CreateDefaultSubobject<UUWFacialAnimComponent>(TEXT("FacialAnim"));

	// Debug visualization (compiles out in Shipping)
	DebugComp = CreateDefaultSubobject<UUWAnimationDebugComponent>(TEXT("AnimDebug"));

	// Style conditioning
	StyleComp = CreateDefaultSubobject<UUWAnimationStyleComponent>(TEXT("AnimStyle"));
}

void AUWMLAnimTestActor::BeginPlay()
{
	Super::BeginPlay();

	UE_LOG(LogUWMLTest, Log, TEXT("=== ML Animation Test Actor Starting ==="));
	UE_LOG(LogUWMLTest, Log, TEXT("Body ONNX: %s"), *BodyOnnxPath);
	UE_LOG(LogUWMLTest, Log, TEXT("Facial ONNX: %s"), *FacialOnnxPath);
	UE_LOG(LogUWMLTest, Log, TEXT("Runtime: %s"), *NNERuntimeName);
	UE_LOG(LogUWMLTest, Log, TEXT("Body ML: %s | Facial ML: %s | Async: %s"),
		bEnableBodyML ? TEXT("ON") : TEXT("OFF"),
		bEnableFacialML ? TEXT("ON") : TEXT("OFF"),
		bAsyncInference ? TEXT("ON") : TEXT("OFF"));

	if (bEnableBodyML)
	{
		InitializeBodyModel();
	}

	if (bEnableFacialML)
	{
		InitializeFacialModel();
	}
}

void AUWMLAnimTestActor::InitializeBodyModel()
{
	if (BodyOnnxPath.IsEmpty())
	{
		UE_LOG(LogUWMLTest, Warning, TEXT("Body ONNX path is empty — skipping body model init."));
		return;
	}

	if (!BodyInferenceComp)
	{
		return;
	}

	// Configure the inference component's ModelConfig directly (it's a public UPROPERTY)
	BodyInferenceComp->ModelConfig.OnnxFilePath = BodyOnnxPath;
	BodyInferenceComp->ModelConfig.NNERuntimeName = NNERuntimeName;
	BodyInferenceComp->ModelConfig.bAsyncInference = bAsyncInference;

	// Initialize the NNE model
	const bool bLoaded = BodyInferenceComp->InitializeModel();
	bBodyModelReady = BodyInferenceComp->IsModelReady();

	if (bLoaded)
	{
		UE_LOG(LogUWMLTest, Log, TEXT("Body model loaded successfully."));
	}
	else
	{
		UE_LOG(LogUWMLTest, Warning, TEXT("Body model failed to load from: %s"), *BodyOnnxPath);
	}

	// Now initialize the ML controller (it will find BodyInferenceComp as a sibling)
	if (MLControllerComp)
	{
		const bool bControllerReady = MLControllerComp->Initialize();
		UE_LOG(LogUWMLTest, Log, TEXT("MLController initialized: %s"), bControllerReady ? TEXT("YES") : TEXT("NO"));
	}
}

void AUWMLAnimTestActor::InitializeFacialModel()
{
	if (FacialOnnxPath.IsEmpty())
	{
		UE_LOG(LogUWMLTest, Warning, TEXT("Facial ONNX path is empty — skipping facial model init."));
		return;
	}

	if (!FacialComp || !FacialInferenceComp)
	{
		return;
	}

	// Configure the dedicated facial inference component
	FacialInferenceComp->ModelConfig.OnnxFilePath = FacialOnnxPath;
	FacialInferenceComp->ModelConfig.NNERuntimeName = NNERuntimeName;
	FacialInferenceComp->ModelConfig.bAsyncInference = bAsyncInference;

	// Wire the facial component to use the dedicated facial inference component
	FacialComp->FacialInferenceComp = FacialInferenceComp;
	FacialComp->FacialModelConfig.OnnxFilePath = FacialOnnxPath;
	FacialComp->FacialModelConfig.NNERuntimeName = NNERuntimeName;

	// FacialAnimComponent handles its own model initialization in BeginPlay,
	// but BeginPlay has already run by this point. The facial inference component
	// needs to be initialized explicitly.
	const bool bLoaded = FacialInferenceComp->InitializeModel();
	bFacialModelReady = FacialComp->IsFacialModelActive();

	if (bLoaded)
	{
		UE_LOG(LogUWMLTest, Log, TEXT("Facial inference component loaded."));
	}
	else
	{
		UE_LOG(LogUWMLTest, Warning, TEXT("Facial model failed to load from: %s"), *FacialOnnxPath);
	}

	UE_LOG(LogUWMLTest, Log, TEXT("Facial animation active: %s"),
		bFacialModelReady ? TEXT("YES") : TEXT("NO"));
}

void AUWMLAnimTestActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Update status properties for Details panel display
	if (BodyInferenceComp)
	{
		bBodyModelReady = BodyInferenceComp->IsModelReady();
		LastBodyInferenceTimeMs = BodyInferenceComp->LastInferenceTimeMs;
		TotalBodyInferences = BodyInferenceComp->TotalInferenceCount;
	}

	if (FacialComp)
	{
		bFacialModelReady = FacialComp->IsFacialModelActive();
	}

	// Auto-cycle styles
	if (bAutoCycleStyles)
	{
		UpdateStyleCycle(DeltaTime);
	}

	// Generate test audio for facial
	if (bGenerateTestAudio && bEnableFacialML && FacialComp)
	{
		GenerateTestAudioInput();
	}
}

void AUWMLAnimTestActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UE_LOG(LogUWMLTest, Log, TEXT("=== ML Animation Test Actor Stopping ==="));
	UE_LOG(LogUWMLTest, Log, TEXT("Total body inferences: %lld | Last latency: %.2f ms"),
		TotalBodyInferences, LastBodyInferenceTimeMs);

	if (BodyInferenceComp)
	{
		BodyInferenceComp->ReleaseModel();
	}
	if (FacialInferenceComp)
	{
		FacialInferenceComp->ReleaseModel();
	}

	Super::EndPlay(EndPlayReason);
}

void AUWMLAnimTestActor::ReloadBodyModel()
{
	if (BodyInferenceComp)
	{
		BodyInferenceComp->ReleaseModel();
	}

	if (BodyOnnxPath.IsEmpty())
	{
		UE_LOG(LogUWMLTest, Warning, TEXT("ReloadBodyModel: BodyOnnxPath is empty."));
		return;
	}

	if (BodyInferenceComp)
	{
		BodyInferenceComp->ModelConfig.OnnxFilePath = BodyOnnxPath;
		BodyInferenceComp->ModelConfig.NNERuntimeName = NNERuntimeName;
		BodyInferenceComp->ModelConfig.bAsyncInference = bAsyncInference;

		const bool bLoaded = BodyInferenceComp->InitializeModel();
		bBodyModelReady = BodyInferenceComp->IsModelReady();
		UE_LOG(LogUWMLTest, Log, TEXT("Body model reloaded: %s"), bLoaded ? TEXT("SUCCESS") : TEXT("FAILED"));
	}

	// Re-init controller so it picks up the new model state
	if (MLControllerComp)
	{
		MLControllerComp->Initialize();
	}
}

void AUWMLAnimTestActor::ReloadFacialModel()
{
	if (FacialInferenceComp)
	{
		FacialInferenceComp->ReleaseModel();
	}

	if (FacialOnnxPath.IsEmpty())
	{
		UE_LOG(LogUWMLTest, Warning, TEXT("ReloadFacialModel: FacialOnnxPath is empty."));
		return;
	}

	if (FacialInferenceComp && FacialComp)
	{
		FacialInferenceComp->ModelConfig.OnnxFilePath = FacialOnnxPath;
		FacialInferenceComp->ModelConfig.NNERuntimeName = NNERuntimeName;
		FacialInferenceComp->ModelConfig.bAsyncInference = bAsyncInference;

		FacialComp->FacialInferenceComp = FacialInferenceComp;
		FacialComp->FacialModelConfig.OnnxFilePath = FacialOnnxPath;
		FacialComp->FacialModelConfig.NNERuntimeName = NNERuntimeName;

		const bool bLoaded = FacialInferenceComp->InitializeModel();
		bFacialModelReady = FacialComp->IsFacialModelActive();
		UE_LOG(LogUWMLTest, Log, TEXT("Facial model reloaded: %s"), bLoaded ? TEXT("SUCCESS") : TEXT("FAILED"));
	}
}

void AUWMLAnimTestActor::RunTestInference()
{
	if (!BodyInferenceComp || !BodyInferenceComp->IsModelReady())
	{
		UE_LOG(LogUWMLTest, Warning, TEXT("Cannot run test inference — body model not ready."));
		return;
	}

	// Build a zero-filled test input to verify the pipeline works.
	// Size = NumInputFeatures if configured, otherwise use the default 22-joint pose vector (132 + 5 conditioning = 137)
	int32 InputSize = BodyInferenceComp->ModelConfig.NumInputFeatures;
	if (InputSize <= 0)
	{
		InputSize = 137; // 22 joints * 6 floats + 5 style conditioning
	}

	TArray<float> TestInput;
	TestInput.SetNumZeroed(InputSize);

	UE_LOG(LogUWMLTest, Log, TEXT("Running test inference with %d-element zero vector..."), InputSize);

	BodyInferenceComp->SetInputData(TestInput);
	const bool bSuccess = BodyInferenceComp->RunInference();

	if (!bSuccess)
	{
		UE_LOG(LogUWMLTest, Warning, TEXT("RunInference returned false."));
		return;
	}

	// In async mode, the output won't be available immediately (one-frame latency).
	// In sync mode, it's available now.
	if (!BodyInferenceComp->ModelConfig.bAsyncInference)
	{
		const TArray<float>& Output = BodyInferenceComp->GetOutputData();
		UE_LOG(LogUWMLTest, Log, TEXT("Output size: %d elements"), Output.Num());

		// Log first 10 values as a preview
		FString OutputPreview;
		const int32 PreviewCount = FMath::Min(Output.Num(), 10);
		for (int32 i = 0; i < PreviewCount; ++i)
		{
			OutputPreview += FString::Printf(TEXT("%.4f "), Output[i]);
		}
		if (Output.Num() > PreviewCount)
		{
			OutputPreview += TEXT("...");
		}
		UE_LOG(LogUWMLTest, Log, TEXT("Output preview: [%s]"), *OutputPreview);
	}
	else
	{
		UE_LOG(LogUWMLTest, Log, TEXT("Async inference dispatched. Output will be available next frame via GetOutputData()."));
	}

	UE_LOG(LogUWMLTest, Log, TEXT("Last inference time: %.2f ms"), BodyInferenceComp->LastInferenceTimeMs);
}

void AUWMLAnimTestActor::LogModelDetails()
{
	UE_LOG(LogUWMLTest, Log, TEXT("=== Model Details ==="));
	UE_LOG(LogUWMLTest, Log, TEXT("Body ONNX Path: %s"), *BodyOnnxPath);
	UE_LOG(LogUWMLTest, Log, TEXT("Facial ONNX Path: %s"), *FacialOnnxPath);
	UE_LOG(LogUWMLTest, Log, TEXT("Runtime: %s"), *NNERuntimeName);
	UE_LOG(LogUWMLTest, Log, TEXT("Async: %s"), bAsyncInference ? TEXT("Yes") : TEXT("No"));

	if (BodyInferenceComp)
	{
		UE_LOG(LogUWMLTest, Log, TEXT("--- Body Model ---"));
		UE_LOG(LogUWMLTest, Log, TEXT("  Ready: %s"), BodyInferenceComp->IsModelReady() ? TEXT("Yes") : TEXT("No"));
		UE_LOG(LogUWMLTest, Log, TEXT("  NumInputFeatures: %d"), BodyInferenceComp->ModelConfig.NumInputFeatures);
		UE_LOG(LogUWMLTest, Log, TEXT("  NumInputJoints: %d"), BodyInferenceComp->ModelConfig.NumInputJoints);
		UE_LOG(LogUWMLTest, Log, TEXT("  NumOutputJoints: %d"), BodyInferenceComp->ModelConfig.NumOutputJoints);
		UE_LOG(LogUWMLTest, Log, TEXT("  ConditioningDim: %d"), BodyInferenceComp->ModelConfig.ConditioningDim);
		UE_LOG(LogUWMLTest, Log, TEXT("  UseGPU: %s"), BodyInferenceComp->ModelConfig.bUseGPU ? TEXT("Yes") : TEXT("No"));
		UE_LOG(LogUWMLTest, Log, TEXT("  Total inferences: %lld"), BodyInferenceComp->TotalInferenceCount);
		UE_LOG(LogUWMLTest, Log, TEXT("  Last inference: %.2f ms"), BodyInferenceComp->LastInferenceTimeMs);
	}

	if (FacialInferenceComp)
	{
		UE_LOG(LogUWMLTest, Log, TEXT("--- Facial Model ---"));
		UE_LOG(LogUWMLTest, Log, TEXT("  Ready: %s"), FacialInferenceComp->IsModelReady() ? TEXT("Yes") : TEXT("No"));
		UE_LOG(LogUWMLTest, Log, TEXT("  Total inferences: %lld"), FacialInferenceComp->TotalInferenceCount);
		UE_LOG(LogUWMLTest, Log, TEXT("  Last inference: %.2f ms"), FacialInferenceComp->LastInferenceTimeMs);
	}

	if (FacialComp)
	{
		UE_LOG(LogUWMLTest, Log, TEXT("  Facial active: %s"), FacialComp->IsFacialModelActive() ? TEXT("Yes") : TEXT("No"));
	}

	if (MLControllerComp)
	{
		UE_LOG(LogUWMLTest, Log, TEXT("--- ML Controller ---"));
		UE_LOG(LogUWMLTest, Log, TEXT("  Active: %s"), MLControllerComp->bMLActive ? TEXT("Yes") : TEXT("No"));
		UE_LOG(LogUWMLTest, Log, TEXT("  LOD: %d"), MLControllerComp->LODLevel);
		UE_LOG(LogUWMLTest, Log, TEXT("  Inference interval: %.3f s"), MLControllerComp->InferenceInterval);
		UE_LOG(LogUWMLTest, Log, TEXT("  Max distance: %.0f"), MLControllerComp->MaxInferenceDistance);
	}
}

void AUWMLAnimTestActor::SetTestStyleIndex(int32 NewIndex)
{
	StyleIndex = FMath::Clamp(NewIndex, 0, 99);
	UE_LOG(LogUWMLTest, Log, TEXT("Style index set to: %d"), StyleIndex);

	// If we have a style component, set an override with the energy derived from style index
	// (This is a simple test mapping — real conditioning comes from personality)
	if (StyleComp)
	{
		FUWAnimationStyleParams Override;
		Override.Energy = static_cast<float>(StyleIndex) / 99.0f;
		StyleComp->SetStyleOverride(Override);
	}
}

void AUWMLAnimTestActor::UpdateStyleCycle(float DeltaTime)
{
	StyleCycleTimer += DeltaTime;
	if (StyleCycleTimer >= StyleCyclePeriod)
	{
		StyleCycleTimer = 0.0f;
		SetTestStyleIndex((StyleIndex + 1) % 100);
		UE_LOG(LogUWMLTest, Verbose, TEXT("Style cycled to: %d"), StyleIndex);
	}
}

void AUWMLAnimTestActor::GenerateTestAudioInput()
{
	if (!FacialComp)
	{
		return;
	}

	// Generate a simple sine wave as test audio features.
	// Real audio would come from microphone or audio file.
	const float Time = GetWorld()->GetTimeSeconds();
	const int32 AudioFeatureSize = 80; // Typical mel spectrogram bin count

	TArray<float> TestAudioFeatures;
	TestAudioFeatures.SetNum(AudioFeatureSize);

	for (int32 i = 0; i < AudioFeatureSize; ++i)
	{
		// Sine wave at slightly different frequencies per bin
		const float Freq = TestAudioFrequency * (1.0f + i * 0.01f);
		TestAudioFeatures[i] = FMath::Sin(Time * Freq * UE_TWO_PI) * 0.5f + 0.5f;
	}

	FacialComp->SetAudioInput(TestAudioFeatures);
}
