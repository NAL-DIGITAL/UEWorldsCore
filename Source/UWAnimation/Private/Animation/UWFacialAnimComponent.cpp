// Copyright NALWorlds Team. All Rights Reserved.

#include "Animation/UWFacialAnimComponent.h"
#include "ML/UWNNEInferenceComponent.h"
#include "UWAnimationModule.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"

// ============================================================================
// 52 ARKit Blendshape Names (Apple ARKit standard)
// ============================================================================

const FName UUWFacialAnimComponent::ARKitBlendshapeNames[UW_ARKIT_BLENDSHAPE_COUNT] =
{
	// Eyes
	FName(TEXT("eyeBlinkLeft")),           //  0
	FName(TEXT("eyeBlinkRight")),          //  1
	FName(TEXT("eyeLookDownLeft")),        //  2
	FName(TEXT("eyeLookDownRight")),       //  3
	FName(TEXT("eyeLookInLeft")),          //  4
	FName(TEXT("eyeLookInRight")),         //  5
	FName(TEXT("eyeLookOutLeft")),         //  6
	FName(TEXT("eyeLookOutRight")),        //  7
	FName(TEXT("eyeLookUpLeft")),          //  8
	FName(TEXT("eyeLookUpRight")),         //  9
	FName(TEXT("eyeSquintLeft")),          // 10
	FName(TEXT("eyeSquintRight")),         // 11
	FName(TEXT("eyeWideLeft")),            // 12
	FName(TEXT("eyeWideRight")),           // 13

	// Jaw
	FName(TEXT("jawForward")),             // 14
	FName(TEXT("jawLeft")),                // 15
	FName(TEXT("jawRight")),               // 16
	FName(TEXT("jawOpen")),                // 17

	// Mouth
	FName(TEXT("mouthClose")),             // 18
	FName(TEXT("mouthFunnel")),            // 19
	FName(TEXT("mouthPucker")),            // 20
	FName(TEXT("mouthLeft")),              // 21
	FName(TEXT("mouthRight")),             // 22
	FName(TEXT("mouthSmileLeft")),         // 23
	FName(TEXT("mouthSmileRight")),        // 24
	FName(TEXT("mouthFrownLeft")),         // 25
	FName(TEXT("mouthFrownRight")),        // 26
	FName(TEXT("mouthDimpleLeft")),        // 27
	FName(TEXT("mouthDimpleRight")),       // 28
	FName(TEXT("mouthStretchLeft")),       // 29
	FName(TEXT("mouthStretchRight")),      // 30
	FName(TEXT("mouthRollLower")),         // 31
	FName(TEXT("mouthRollUpper")),         // 32
	FName(TEXT("mouthShrugLower")),        // 33
	FName(TEXT("mouthShrugUpper")),        // 34
	FName(TEXT("mouthPressLeft")),         // 35
	FName(TEXT("mouthPressRight")),        // 36
	FName(TEXT("mouthLowerDownLeft")),     // 37
	FName(TEXT("mouthLowerDownRight")),    // 38
	FName(TEXT("mouthUpperUpLeft")),       // 39
	FName(TEXT("mouthUpperUpRight")),      // 40

	// Brow
	FName(TEXT("browDownLeft")),           // 41
	FName(TEXT("browDownRight")),          // 42
	FName(TEXT("browInnerUp")),            // 43
	FName(TEXT("browOuterUpLeft")),        // 44
	FName(TEXT("browOuterUpRight")),       // 45

	// Cheek
	FName(TEXT("cheekPuff")),              // 46
	FName(TEXT("cheekSquintLeft")),        // 47
	FName(TEXT("cheekSquintRight")),       // 48

	// Nose
	FName(TEXT("noseSneerLeft")),          // 49
	FName(TEXT("noseSneerRight")),         // 50

	// Tongue
	FName(TEXT("tongueOut")),              // 51
};

// ============================================================================
// Constructor
// ============================================================================

UUWFacialAnimComponent::UUWFacialAnimComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	SetIsReplicatedByDefault(false);

	CurrentWeights.SetNumZeroed(UW_ARKIT_BLENDSHAPE_COUNT);
	TargetWeights.SetNumZeroed(UW_ARKIT_BLENDSHAPE_COUNT);
}

// ============================================================================
// Static Accessors
// ============================================================================

const TArray<FName>& UUWFacialAnimComponent::GetARKitBlendshapeNames()
{
	// Thread-safe initialization via file-scope static with lambda (C++11 guarantees one-time init)
	static const TArray<FName> NamesArray = []()
	{
		TArray<FName> Result;
		Result.Reserve(UW_ARKIT_BLENDSHAPE_COUNT);
		for (int32 i = 0; i < UW_ARKIT_BLENDSHAPE_COUNT; ++i)
		{
			Result.Add(ARKitBlendshapeNames[i]);
		}
		return Result;
	}();
	return NamesArray;
}

// ============================================================================
// Lifecycle
// ============================================================================

void UUWFacialAnimComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		UE_LOG(LogUWAnimation, Warning, TEXT("UWFacialAnimComponent: No owning actor"));
		return;
	}

	// Auto-find inference component if not set
	if (!FacialInferenceComp)
	{
		// Look for a second NNE inference component (the first is typically body)
		TArray<UUWNNEInferenceComponent*> InferenceComps;
		Owner->GetComponents<UUWNNEInferenceComponent>(InferenceComps);

		if (InferenceComps.Num() > 1)
		{
			// Prefer the second one (first is body, second is face)
			FacialInferenceComp = InferenceComps[1];
		}
		else if (InferenceComps.Num() == 1)
		{
			FacialInferenceComp = InferenceComps[0];
		}

		if (FacialInferenceComp)
		{
			UE_LOG(LogUWAnimation, Verbose, TEXT("%s: Auto-found facial inference component"), *Owner->GetName());
		}
	}

	// Auto-find mesh component if not set
	if (!MeshComp)
	{
		if (ACharacter* Character = Cast<ACharacter>(Owner))
		{
			MeshComp = Character->GetMesh();
		}
		else
		{
			MeshComp = Owner->FindComponentByClass<USkeletalMeshComponent>();
		}

		if (MeshComp)
		{
			UE_LOG(LogUWAnimation, Verbose, TEXT("%s: Auto-found skeletal mesh component"), *Owner->GetName());
		}
	}

	// Initialize the facial model
	if (InitializeFacialModel())
	{
		UE_LOG(LogUWAnimation, Log, TEXT("%s: Facial animation model initialized (%.0f FPS inference)"),
			*Owner->GetName(), InferenceRate);
	}
	else
	{
		UE_LOG(LogUWAnimation, Warning, TEXT("%s: Facial animation model failed to initialize — running without inference"),
			*Owner->GetName());
	}
}

void UUWFacialAnimComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bModelActive = false;

	// Reset all morph targets to zero on cleanup
	if (MeshComp)
	{
		for (int32 i = 0; i < UW_ARKIT_BLENDSHAPE_COUNT; ++i)
		{
			MeshComp->SetMorphTarget(ARKitBlendshapeNames[i], 0.0f);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void UUWFacialAnimComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Step 1: Accumulate time and run inference at configured rate
	if (bModelActive && FacialInferenceComp && FacialInferenceComp->IsModelReady())
	{
		TimeSinceLastInference += DeltaTime;
		const float InferenceInterval = 1.0f / FMath::Max(InferenceRate, 1.0f);

		if (TimeSinceLastInference >= InferenceInterval)
		{
			TimeSinceLastInference -= InferenceInterval;

			// Prevent accumulation if we fall behind
			if (TimeSinceLastInference > InferenceInterval)
			{
				TimeSinceLastInference = 0.0f;
			}

			// Build input tensor
			TArray<float> InputTensor;
			BuildInputTensor(InputTensor);

			if (InputTensor.Num() > 0)
			{
				// Feed to inference component
				FacialInferenceComp->SetInputData(InputTensor);
				FacialInferenceComp->RunInference();
			}

			// Parse the latest available output (may be from previous frame in async mode)
			const TArray<float>& OutputData = FacialInferenceComp->GetOutputData();
			if (OutputData.Num() >= UW_ARKIT_BLENDSHAPE_COUNT)
			{
				ParseInferenceOutput(OutputData);
			}
		}
	}

	// Step 2: Always smooth-blend weights (even without new inference data)
	BlendWeights(DeltaTime);

	// Step 3: Apply morph targets to mesh
	ApplyMorphTargets();
}

// ============================================================================
// Input API
// ============================================================================

void UUWFacialAnimComponent::SetAudioInput(const TArray<float>& AudioFeatures)
{
	AudioFeatureBuffer = AudioFeatures;
}

void UUWFacialAnimComponent::SetEmotionInput(const TArray<float>& EmotionVector)
{
	EmotionVectorBuffer = EmotionVector;
}

// ============================================================================
// Internal — Model Initialization
// ============================================================================

bool UUWFacialAnimComponent::InitializeFacialModel()
{
	if (!FacialInferenceComp)
	{
		UE_LOG(LogUWAnimation, Warning, TEXT("UWFacialAnimComponent: No inference component available"));
		return false;
	}

	// Apply our facial model config to the inference component
	FacialInferenceComp->ModelConfig = FacialModelConfig;

	// Attempt initialization
	if (!FacialInferenceComp->InitializeModel())
	{
		UE_LOG(LogUWAnimation, Error, TEXT("UWFacialAnimComponent: Failed to initialize NNE model"));
		return false;
	}

	bModelActive = true;
	return true;
}

// ============================================================================
// Internal — Input Building
// ============================================================================

void UUWFacialAnimComponent::BuildInputTensor(TArray<float>& OutInput) const
{
	OutInput.Reset();

	// Audio features are the primary input
	if (AudioFeatureBuffer.Num() > 0)
	{
		OutInput.Append(AudioFeatureBuffer);
	}

	// Optionally append emotion vector as conditioning
	if (bUseEmotionInput && EmotionVectorBuffer.Num() > 0)
	{
		OutInput.Append(EmotionVectorBuffer);
	}
}

// ============================================================================
// Internal — Output Parsing
// ============================================================================

void UUWFacialAnimComponent::ParseInferenceOutput(const TArray<float>& OutputData)
{
	// The model outputs at least 52 floats corresponding to ARKit blendshapes.
	// Clamp each to [0, 1] range as morph target weights.
	for (int32 i = 0; i < UW_ARKIT_BLENDSHAPE_COUNT; ++i)
	{
		TargetWeights[i] = FMath::Clamp(OutputData[i], 0.0f, 1.0f);
	}
}

// ============================================================================
// Internal — Weight Blending
// ============================================================================

void UUWFacialAnimComponent::BlendWeights(float DeltaTime)
{
	const float Alpha = FMath::Clamp(BlendSpeed * DeltaTime, 0.0f, 1.0f);

	for (int32 i = 0; i < UW_ARKIT_BLENDSHAPE_COUNT; ++i)
	{
		CurrentWeights[i] = FMath::Lerp(CurrentWeights[i], TargetWeights[i], Alpha);
	}
}

// ============================================================================
// Internal — Morph Target Application
// ============================================================================

void UUWFacialAnimComponent::ApplyMorphTargets()
{
	if (!MeshComp)
	{
		return;
	}

	for (int32 i = 0; i < UW_ARKIT_BLENDSHAPE_COUNT; ++i)
	{
		MeshComp->SetMorphTarget(ARKitBlendshapeNames[i], CurrentWeights[i]);
	}
}
