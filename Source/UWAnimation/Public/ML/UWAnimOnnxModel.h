// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "NNETypes.h"

class UNNEModelData;
namespace UE::NNE { class IModelInstanceCPU; class IModelCPU; }

/**
 * Lightweight wrapper around UE NNE for loading and running ONNX models.
 * Follows proven FUWVTOnnxModel pattern from UWVisionTagger.
 *
 * Supports loading from file path or UNNEModelData asset.
 * Handles buffer allocation, shape management, and sync inference.
 * For async inference, see UUWNNEInferenceComponent which wraps this.
 */
class UWANIMATION_API FUWAnimOnnxModel
{
public:
	FUWAnimOnnxModel();
	~FUWAnimOnnxModel();

	FUWAnimOnnxModel(const FUWAnimOnnxModel&) = delete;
	FUWAnimOnnxModel& operator=(const FUWAnimOnnxModel&) = delete;
	FUWAnimOnnxModel(FUWAnimOnnxModel&&);
	FUWAnimOnnxModel& operator=(FUWAnimOnnxModel&&);

	/** Load ONNX model from a file on disk (does file I/O + NNE init — call on game thread). */
	bool LoadFromFile(const FString& FilePath, const FString& RuntimeName = TEXT("NNERuntimeORTCpu"));

	/** Load ONNX model from pre-loaded file bytes (NNE init only — must be called on game thread). */
	bool LoadFromFileData(TConstArrayView<uint8> FileData, const FString& DebugName, const FString& RuntimeName = TEXT("NNERuntimeORTCpu"));

	/** Load ONNX model from an already-loaded UNNEModelData asset. */
	bool LoadFromAsset(UNNEModelData* ModelData, const FString& RuntimeName = TEXT("NNERuntimeORTCpu"));

	bool IsLoaded() const;

	// ----- Tensor info -----
	int32 GetNumInputs() const;
	int32 GetNumOutputs() const;
	UE::NNE::FTensorDesc GetInputDesc(int32 Index) const;
	UE::NNE::FTensorDesc GetOutputDesc(int32 Index) const;

	// ----- Shape management -----
	bool SetInputShape(int32 Index, TConstArrayView<uint32> Dimensions);
	bool SetInputShapes(TConstArrayView<UE::NNE::FTensorShape> Shapes);

	// ----- Input data -----
	void SetInputData(int32 Index, const void* Data, uint64 SizeInBytes);

	template<typename T>
	void SetInputData(int32 Index, const TArray<T>& Data)
	{
		SetInputData(Index, Data.GetData(), Data.Num() * sizeof(T));
	}

	// ----- Inference -----
	bool RunSync();

	// ----- Output data -----
	template<typename T>
	TConstArrayView<T> GetOutputData(int32 Index) const
	{
		if (!OutputBuffers.IsValidIndex(Index) || OutputBuffers[Index].Num() == 0)
		{
			return {};
		}
		return TConstArrayView<T>(
			reinterpret_cast<const T*>(OutputBuffers[Index].GetData()),
			OutputBuffers[Index].Num() / sizeof(T)
		);
	}

	/** Log input/output tensor info for debugging. */
	void LogModelInfo() const;

private:
	bool CreateInstance(UNNEModelData* ModelData, const FString& RuntimeName);
	void AllocateBuffers();

	TObjectPtr<UNNEModelData> ModelDataAsset;
	TSharedPtr<UE::NNE::IModelCPU> Model;
	TSharedPtr<UE::NNE::IModelInstanceCPU> ModelInstance;

	TArray<TArray<uint8>> InputBuffers;
	TArray<TArray<uint8>> OutputBuffers;
	TArray<UE::NNE::FTensorShape> CurrentInputShapes;
	bool bShapesSet = false;
};
