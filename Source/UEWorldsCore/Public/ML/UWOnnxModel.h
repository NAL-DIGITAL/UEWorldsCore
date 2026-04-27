// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "NNETypes.h"

class UNNEModelData;
namespace UE::NNE { class IModelInstanceCPU; class IModelCPU; }

/**
 * FUWOnnxModel — unified ONNX inference wrapper using UE NNE.
 *
 * Shared by UWAnimation, UWMotionCapture, and UWVisionTagger.
 * Handles model loading (file/asset/raw bytes), shape management,
 * buffer allocation, and synchronous CPU inference.
 *
 * Usage:
 *   FUWOnnxModel Model;
 *   Model.LoadFromFile(TEXT("path/to/model.onnx"));
 *   Model.SetInputShape(0, {1, 3, 256, 256});
 *   Model.SetInputData(0, FloatBuffer);
 *   Model.RunSync();
 *   TConstArrayView<float> Output = Model.GetOutputData<float>(0);
 */
class UEWORLDSCORE_API FUWOnnxModel
{
public:
	FUWOnnxModel();
	~FUWOnnxModel();

	FUWOnnxModel(const FUWOnnxModel&) = delete;
	FUWOnnxModel& operator=(const FUWOnnxModel&) = delete;
	FUWOnnxModel(FUWOnnxModel&&);
	FUWOnnxModel& operator=(FUWOnnxModel&&);

	/** Load ONNX model from a file on disk. */
	bool LoadFromFile(const FString& FilePath, const FString& RuntimeName = TEXT("NNERuntimeORTCpu"));

	/** Load ONNX model from pre-loaded file bytes. */
	bool LoadFromFileData(TConstArrayView<uint8> FileData, const FString& DebugName, const FString& RuntimeName = TEXT("NNERuntimeORTCpu"));

	/** Load ONNX model from an already-imported UNNEModelData asset. */
	bool LoadFromAsset(UNNEModelData* ModelData, const FString& RuntimeName = TEXT("NNERuntimeORTCpu"));

	/** @return true if the model is loaded and ready for inference. */
	bool IsLoaded() const;

	// ----- Tensor info -----
	int32 GetNumInputs() const;
	int32 GetNumOutputs() const;
	UE::NNE::FTensorDesc GetInputDesc(int32 Index) const;
	UE::NNE::FTensorDesc GetOutputDesc(int32 Index) const;

	// ----- Shape management -----
	bool SetInputShapes(TConstArrayView<UE::NNE::FTensorShape> Shapes);
	bool SetInputShape(int32 Index, TConstArrayView<uint32> Dimensions);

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

	/** Get raw output buffer bytes. */
	TConstArrayView<uint8> GetOutputRawData(int32 Index) const;

	/** Log input/output tensor descriptions for debugging. */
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
