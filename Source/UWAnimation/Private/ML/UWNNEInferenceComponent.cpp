// Copyright NALWorlds Team. All Rights Reserved.

#include "ML/UWNNEInferenceComponent.h"
#include "ML/UWAnimOnnxModel.h"
#include "NNEModelData.h"
#include "UWAnimationModule.h"
#include "Async/Async.h"
#include "HAL/PlatformTime.h"

UUWNNEInferenceComponent::UUWNNEInferenceComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(false);
}

void UUWNNEInferenceComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UUWNNEInferenceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ReleaseModel();
	Super::EndPlay(EndPlayReason);
}

bool UUWNNEInferenceComponent::InitializeModel()
{
	if (bModelReady)
	{
		UE_LOG(LogUWAnimation, Warning, TEXT("Model already initialized. Call ReleaseModel() first."));
		return true;
	}

	OnnxModel = MakeShared<FUWAnimOnnxModel>();

	// Determine model path
	FString ModelPath = ModelConfig.OnnxFilePath;
	if (ModelPath.IsEmpty() && ModelConfig.ModelDataAsset.IsValid())
	{
		// Load from asset reference
		UNNEModelData* ModelData = Cast<UNNEModelData>(ModelConfig.ModelDataAsset.LoadSynchronous());
		if (!ModelData)
		{
			UE_LOG(LogUWAnimation, Error, TEXT("Failed to load NNE model data asset"));
			return false;
		}
		if (!OnnxModel->LoadFromAsset(ModelData, ModelConfig.NNERuntimeName))
		{
			return false;
		}
	}
	else if (!ModelPath.IsEmpty())
	{
		// Load from file path
		if (!OnnxModel->LoadFromFile(ModelPath, ModelConfig.NNERuntimeName))
		{
			return false;
		}
	}
	else
	{
		UE_LOG(LogUWAnimation, Error, TEXT("No model path or asset specified"));
		return false;
	}

	// Set initial input shapes if we know the input size
	const int32 InputSize = ModelConfig.NumInputFeatures;
	if (InputSize > 0 && OnnxModel->GetNumInputs() > 0)
	{
		TArray<uint32> Dims = { 1, static_cast<uint32>(InputSize) };
		OnnxModel->SetInputShape(0, Dims);
	}

	bModelReady = true;
	UE_LOG(LogUWAnimation, Log, TEXT("Animation ML model ready: %d inputs, %d outputs"),
		OnnxModel->GetNumInputs(), OnnxModel->GetNumOutputs());
	return true;
}

void UUWNNEInferenceComponent::ReleaseModel()
{
	// Wait for any in-flight async inference to avoid accessing model during destruction
	// by holding the model access lock
	FScopeLock ModelLock(&ModelAccessMutex);
	FScopeLock InputLock(&InferenceMutex);

	OnnxModel.Reset();
	bModelReady = false;
	bInferenceInProgress.Store(false);
	InputBuffer.Empty();
	OutputBufferA.Empty();
	OutputBufferB.Empty();
}

void UUWNNEInferenceComponent::SetInputData(const TArray<float>& InputData)
{
	FScopeLock Lock(&InferenceMutex);
	InputBuffer = InputData;
}

bool UUWNNEInferenceComponent::RunInference()
{
	if (!bModelReady || !OnnxModel.IsValid())
	{
		UE_LOG(LogUWAnimation, Warning, TEXT("Cannot run inference — model not ready"));
		return false;
	}

	if (ModelConfig.bAsyncInference)
	{
		return RunInferenceAsync();
	}
	return RunInferenceSync();
}

bool UUWNNEInferenceComponent::RunInferenceSync()
{
	if (!OnnxModel.IsValid() || !OnnxModel->IsLoaded())
	{
		return false;
	}

	const double StartTime = FPlatformTime::Seconds();

	// Lock model for exclusive access during sync inference
	FScopeLock ModelLock(&ModelAccessMutex);

	// Update input shape if needed
	if (InputBuffer.Num() > 0)
	{
		TArray<uint32> Dims = { 1, static_cast<uint32>(InputBuffer.Num()) };
		OnnxModel->SetInputShape(0, Dims);
		OnnxModel->SetInputData(0, InputBuffer);
	}

	if (!OnnxModel->RunSync())
	{
		UE_LOG(LogUWAnimation, Error, TEXT("NNE RunSync failed"));
		return false;
	}

	// Copy output to the INACTIVE buffer, then swap (proper double-buffer protocol)
	TConstArrayView<float> OutputView = OnnxModel->GetOutputData<float>(0);
	const int32 WriteIdx = 1 - ActiveOutputBuffer.Load();
	TArray<float>& WriteBuffer = (WriteIdx == 0) ? OutputBufferA : OutputBufferB;
	WriteBuffer.SetNum(OutputView.Num());
	FMemory::Memcpy(WriteBuffer.GetData(), OutputView.GetData(), OutputView.Num() * sizeof(float));

	// Swap: make the newly written buffer the active (readable) one
	ActiveOutputBuffer.Store(WriteIdx);

	const double EndTime = FPlatformTime::Seconds();
	LastInferenceTimeMs = static_cast<float>((EndTime - StartTime) * 1000.0);
	TotalInferenceCount++;

	UE_LOG(LogUWAnimation, VeryVerbose, TEXT("Inference #%lld: %.2fms"), TotalInferenceCount, LastInferenceTimeMs);

	return true;
}

bool UUWNNEInferenceComponent::RunInferenceAsync()
{
	if (bInferenceInProgress.Load())
	{
		return false; // Previous inference still running
	}

	bInferenceInProgress.Store(true);

	// Capture input by copy for the async task
	TArray<float> InputCopy;
	{
		FScopeLock Lock(&InferenceMutex);
		InputCopy = InputBuffer;
	}

	TWeakObjectPtr<UUWNNEInferenceComponent> WeakThis(this);
	TSharedPtr<FUWAnimOnnxModel> ModelPtr = OnnxModel;
	// Capture pointer to model access mutex for thread-safe model access
	FCriticalSection* ModelMutexPtr = &ModelAccessMutex;

	Async(EAsyncExecution::TaskGraph, [WeakThis, InputCopy, ModelPtr, ModelMutexPtr]()
	{
		if (!ModelPtr.IsValid() || !ModelPtr->IsLoaded())
		{
			// Notify game thread that inference is done (failed)
			AsyncTask(ENamedThreads::GameThread, [WeakThis]()
			{
				if (UUWNNEInferenceComponent* Self = WeakThis.Get())
				{
					Self->bInferenceInProgress.Store(false);
				}
			});
			return;
		}

		const double StartTime = FPlatformTime::Seconds();

		// Lock model for exclusive access during async inference
		FScopeLock ModelLock(ModelMutexPtr);

		// Set shapes and data
		TArray<uint32> Dims = { 1, static_cast<uint32>(InputCopy.Num()) };
		ModelPtr->SetInputShape(0, Dims);
		ModelPtr->SetInputData(0, InputCopy);

		const bool bSuccess = ModelPtr->RunSync();

		const double EndTime = FPlatformTime::Seconds();

		// Copy output BEFORE releasing model lock (still under lock)
		TArray<float> OutputCopy;
		if (bSuccess)
		{
			TConstArrayView<float> OutputView = ModelPtr->GetOutputData<float>(0);
			OutputCopy.SetNum(OutputView.Num());
			FMemory::Memcpy(OutputCopy.GetData(), OutputView.GetData(), OutputView.Num() * sizeof(float));
		}

		// Report back to game thread
		AsyncTask(ENamedThreads::GameThread, [WeakThis, bSuccess, StartTime, EndTime, OutputCopy = MoveTemp(OutputCopy)]()
		{
			UUWNNEInferenceComponent* Self = WeakThis.Get();
			if (!Self)
			{
				return;
			}

			Self->bInferenceInProgress.Store(false);

			if (bSuccess)
			{
				// Write to inactive buffer, then swap
				const int32 WriteIdx = 1 - Self->ActiveOutputBuffer.Load();
				TArray<float>& WriteBuffer = (WriteIdx == 0) ? Self->OutputBufferA : Self->OutputBufferB;
				WriteBuffer = OutputCopy;
				Self->ActiveOutputBuffer.Store(WriteIdx);
				Self->LastInferenceTimeMs = static_cast<float>((EndTime - StartTime) * 1000.0);
				Self->TotalInferenceCount++;
			}
			else
			{
				UE_LOG(LogUWAnimation, Warning, TEXT("Async NNE inference failed"));
			}
		});
	});

	return true;
}

const TArray<float>& UUWNNEInferenceComponent::GetOutputData() const
{
	// Return the active (readable) buffer
	return (ActiveOutputBuffer.Load() == 0) ? OutputBufferA : OutputBufferB;
}
