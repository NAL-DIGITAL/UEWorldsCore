// Copyright NALWorlds Team. All Rights Reserved.

#include "ML/UWAnimOnnxModel.h"
#include "UWAnimationModule.h"
#include "NNE.h"
#include "NNEModelData.h"
#include "NNERuntimeCPU.h"
#include "Misc/FileHelper.h"
#include "UObject/Package.h"

FUWAnimOnnxModel::FUWAnimOnnxModel() = default;
FUWAnimOnnxModel::~FUWAnimOnnxModel() = default;
FUWAnimOnnxModel::FUWAnimOnnxModel(FUWAnimOnnxModel&&) = default;
FUWAnimOnnxModel& FUWAnimOnnxModel::operator=(FUWAnimOnnxModel&&) = default;

bool FUWAnimOnnxModel::LoadFromFile(const FString& FilePath, const FString& RuntimeName)
{
	TArray64<uint8> FileData;
	if (!FFileHelper::LoadFileToArray(FileData, *FilePath))
	{
		UE_LOG(LogUWAnimation, Error, TEXT("Failed to load ONNX file: %s"), *FilePath);
		return false;
	}

	UE_LOG(LogUWAnimation, Log, TEXT("Loaded ONNX file: %s (%lld bytes)"), *FilePath, FileData.Num());

	ModelDataAsset = NewObject<UNNEModelData>(GetTransientPackage(), NAME_None, RF_Transient);
	ModelDataAsset->Init(TEXT("onnx"), FileData);

	return CreateInstance(ModelDataAsset, RuntimeName);
}

bool FUWAnimOnnxModel::LoadFromFileData(TConstArrayView<uint8> FileData, const FString& DebugName, const FString& RuntimeName)
{
	UE_LOG(LogUWAnimation, Log, TEXT("Loading ONNX from pre-read data: %s (%lld bytes)"), *DebugName, FileData.Num());

	// Must be called on game thread (NewObject requirement)
	check(IsInGameThread());

	TArray64<uint8> DataCopy(FileData.GetData(), FileData.Num());
	ModelDataAsset = NewObject<UNNEModelData>(GetTransientPackage(), NAME_None, RF_Transient);
	ModelDataAsset->Init(TEXT("onnx"), DataCopy);

	return CreateInstance(ModelDataAsset, RuntimeName);
}

bool FUWAnimOnnxModel::LoadFromAsset(UNNEModelData* ModelData, const FString& RuntimeName)
{
	if (!ModelData)
	{
		UE_LOG(LogUWAnimation, Error, TEXT("Null UNNEModelData asset"));
		return false;
	}

	ModelDataAsset = ModelData;
	return CreateInstance(ModelData, RuntimeName);
}

bool FUWAnimOnnxModel::CreateInstance(UNNEModelData* ModelData, const FString& RuntimeName)
{
	TWeakInterfacePtr<INNERuntimeCPU> Runtime = UE::NNE::GetRuntime<INNERuntimeCPU>(RuntimeName);
	if (!Runtime.IsValid())
	{
		UE_LOG(LogUWAnimation, Error, TEXT("NNE CPU runtime '%s' not found"), *RuntimeName);
		return false;
	}

	if (Runtime->CanCreateModelCPU(ModelData) != INNERuntimeCPU::ECanCreateModelCPUStatus::Ok)
	{
		UE_LOG(LogUWAnimation, Error, TEXT("Runtime '%s' cannot create model"), *RuntimeName);
		return false;
	}

	Model = Runtime->CreateModelCPU(ModelData);
	if (!Model.IsValid())
	{
		UE_LOG(LogUWAnimation, Error, TEXT("Failed to create NNE model"));
		return false;
	}

	ModelInstance = Model->CreateModelInstanceCPU();
	if (!ModelInstance.IsValid())
	{
		UE_LOG(LogUWAnimation, Error, TEXT("Failed to create model instance"));
		return false;
	}

	UE_LOG(LogUWAnimation, Log, TEXT("ONNX model loaded with '%s'"), *RuntimeName);
	LogModelInfo();
	return true;
}

bool FUWAnimOnnxModel::IsLoaded() const { return ModelInstance.IsValid(); }
int32 FUWAnimOnnxModel::GetNumInputs() const { return IsLoaded() ? ModelInstance->GetInputTensorDescs().Num() : 0; }
int32 FUWAnimOnnxModel::GetNumOutputs() const { return IsLoaded() ? ModelInstance->GetOutputTensorDescs().Num() : 0; }
UE::NNE::FTensorDesc FUWAnimOnnxModel::GetInputDesc(int32 Index) const
{
	checkf(IsLoaded() && ModelInstance->GetInputTensorDescs().IsValidIndex(Index),
		TEXT("GetInputDesc: invalid state (loaded=%d, index=%d)"), IsLoaded(), Index);
	return ModelInstance->GetInputTensorDescs()[Index];
}
UE::NNE::FTensorDesc FUWAnimOnnxModel::GetOutputDesc(int32 Index) const
{
	checkf(IsLoaded() && ModelInstance->GetOutputTensorDescs().IsValidIndex(Index),
		TEXT("GetOutputDesc: invalid state (loaded=%d, index=%d)"), IsLoaded(), Index);
	return ModelInstance->GetOutputTensorDescs()[Index];
}

bool FUWAnimOnnxModel::SetInputShapes(TConstArrayView<UE::NNE::FTensorShape> Shapes)
{
	if (!IsLoaded()) return false;
	auto Status = ModelInstance->SetInputTensorShapes(Shapes);
	if (Status != UE::NNE::IModelInstanceCPU::ESetInputTensorShapesStatus::Ok)
	{
		UE_LOG(LogUWAnimation, Error, TEXT("Failed to set input tensor shapes"));
		return false;
	}
	CurrentInputShapes.SetNum(Shapes.Num());
	for (int32 i = 0; i < Shapes.Num(); i++) CurrentInputShapes[i] = Shapes[i];
	bShapesSet = true;
	AllocateBuffers();
	return true;
}

bool FUWAnimOnnxModel::SetInputShape(int32 Index, TConstArrayView<uint32> Dimensions)
{
	if (!IsLoaded()) return false;
	const int32 NumInputs = GetNumInputs();
	if (CurrentInputShapes.Num() != NumInputs)
	{
		CurrentInputShapes.SetNum(NumInputs);
		for (int32 i = 0; i < NumInputs; i++)
		{
			CurrentInputShapes[i] = UE::NNE::FTensorShape::MakeFromSymbolic(
				ModelInstance->GetInputTensorDescs()[i].GetShape());
		}
	}
	CurrentInputShapes[Index] = UE::NNE::FTensorShape::Make(Dimensions);
	return SetInputShapes(CurrentInputShapes);
}

void FUWAnimOnnxModel::SetInputData(int32 Index, const void* Data, uint64 SizeInBytes)
{
	if (!InputBuffers.IsValidIndex(Index))
	{
		UE_LOG(LogUWAnimation, Error, TEXT("SetInputData: invalid buffer index %d (have %d)"), Index, InputBuffers.Num());
		return;
	}
	if (SizeInBytes > static_cast<uint64>(InputBuffers[Index].Num()))
	{
		UE_LOG(LogUWAnimation, Error, TEXT("SetInputData: size %llu exceeds buffer capacity %d"), SizeInBytes, InputBuffers[Index].Num());
		return;
	}
	FMemory::Memcpy(InputBuffers[Index].GetData(), Data, SizeInBytes);
}

bool FUWAnimOnnxModel::RunSync()
{
	if (!IsLoaded() || !bShapesSet) return false;

	TArray<UE::NNE::FTensorBindingCPU> InputBindings;
	InputBindings.Reserve(InputBuffers.Num());
	for (auto& Buffer : InputBuffers)
		InputBindings.Add({Buffer.GetData(), static_cast<uint64>(Buffer.Num())});

	TArray<UE::NNE::FTensorBindingCPU> OutputBindings;
	OutputBindings.Reserve(OutputBuffers.Num());
	for (auto& Buffer : OutputBuffers)
		OutputBindings.Add({Buffer.GetData(), static_cast<uint64>(Buffer.Num())});

	auto Status = ModelInstance->RunSync(InputBindings, OutputBindings);
	if (Status != UE::NNE::IModelInstanceCPU::ERunSyncStatus::Ok)
	{
		UE_LOG(LogUWAnimation, Error, TEXT("RunSync failed"));
		return false;
	}
	return true;
}

void FUWAnimOnnxModel::AllocateBuffers()
{
	if (!IsLoaded() || !bShapesSet) return;

	const auto& InputDescs = ModelInstance->GetInputTensorDescs();
	InputBuffers.SetNum(InputDescs.Num());
	for (int32 i = 0; i < InputDescs.Num(); i++)
	{
		const uint64 ElemSize = UE::NNE::GetTensorDataTypeSizeInBytes(InputDescs[i].GetDataType());
		InputBuffers[i].SetNumZeroed(CurrentInputShapes[i].Volume() * ElemSize);
	}

	const auto OutputShapes = ModelInstance->GetOutputTensorShapes();
	const auto& OutputDescs = ModelInstance->GetOutputTensorDescs();
	OutputBuffers.SetNum(OutputDescs.Num());
	for (int32 i = 0; i < OutputDescs.Num(); i++)
	{
		UE::NNE::FTensorShape Shape = OutputShapes.IsValidIndex(i) ? OutputShapes[i]
			: UE::NNE::FTensorShape::MakeFromSymbolic(OutputDescs[i].GetShape());
		const uint64 ElemSize = UE::NNE::GetTensorDataTypeSizeInBytes(OutputDescs[i].GetDataType());
		OutputBuffers[i].SetNumZeroed(Shape.Volume() * ElemSize);
	}
}

void FUWAnimOnnxModel::LogModelInfo() const
{
	if (!IsLoaded()) return;
	auto Fmt = [](const UE::NNE::FSymbolicTensorShape& S) -> FString {
		FString R = TEXT("[");
		for (int32 i = 0; i < S.Rank(); i++) {
			if (i > 0) R += TEXT(", ");
			R += (S.GetData()[i] < 0) ? TEXT("?") : FString::FromInt(S.GetData()[i]);
		}
		return R + TEXT("]");
	};
	const auto& In = ModelInstance->GetInputTensorDescs();
	UE_LOG(LogUWAnimation, Log, TEXT("Inputs (%d):"), In.Num());
	for (int32 i = 0; i < In.Num(); i++)
		UE_LOG(LogUWAnimation, Log, TEXT("  [%d] '%s' %s"), i, *In[i].GetName(), *Fmt(In[i].GetShape()));
	const auto& Out = ModelInstance->GetOutputTensorDescs();
	UE_LOG(LogUWAnimation, Log, TEXT("Outputs (%d):"), Out.Num());
	for (int32 i = 0; i < Out.Num(); i++)
		UE_LOG(LogUWAnimation, Log, TEXT("  [%d] '%s' %s"), i, *Out[i].GetName(), *Fmt(Out[i].GetShape()));
}
