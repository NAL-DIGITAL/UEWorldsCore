// Copyright NALWorlds Team. All Rights Reserved.

#include "Animation/AnimNode_UWMLPose.h"
#include "UWAnimationModule.h"
#include "Animation/UWAnimationTypes.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimTrace.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(AnimNode_UWMLPose)

// Number of floats per joint in the ML output (6D rotation representation)
static constexpr int32 FloatsPerJoint = 6;

FAnimNode_UWMLPose::FAnimNode_UWMLPose()
	: BlendWeight(1.0f)
	, BodyRegion(EUWAnimBodyRegion::FullBody)
	, bCacheValid(false)
{
}

void FAnimNode_UWMLPose::Initialize_AnyThread(const FAnimationInitializeContext& Context)
{
	DECLARE_SCOPE_HIERARCHICAL_COUNTER_FUNC()

	Super::Initialize_AnyThread(Context);
	BasePose.Initialize(Context);

	bCacheValid = false;
}

void FAnimNode_UWMLPose::CacheBones_AnyThread(const FAnimationCacheBonesContext& Context)
{
	DECLARE_SCOPE_HIERARCHICAL_COUNTER_FUNC()

	Super::CacheBones_AnyThread(Context);
	BasePose.CacheBones(Context);

	// Reset cached data
	CachedMappings.Reset();
	BoneRegionMask.Reset();
	bCacheValid = false;

	const FBoneContainer& RequiredBones = Context.AnimInstanceProxy->GetRequiredBones();
	if (!RequiredBones.IsValid())
	{
		UE_LOG(LogUWAnimation, Warning, TEXT("FAnimNode_UWMLPose::CacheBones: RequiredBones is not valid"));
		return;
	}

	const FReferenceSkeleton& RefSkeleton = RequiredBones.GetReferenceSkeleton();

	// Resolve bone names from JointMapping to compact pose bone indices
	for (const auto& Pair : JointMapping)
	{
		const FName& BoneName = Pair.Key;
		const int32 MLIndex = Pair.Value;

		const int32 MeshBoneIndex = RefSkeleton.FindBoneIndex(BoneName);
		if (MeshBoneIndex == INDEX_NONE)
		{
			UE_LOG(LogUWAnimation, Warning,
				TEXT("FAnimNode_UWMLPose: Bone '%s' not found in skeleton, skipping"),
				*BoneName.ToString());
			continue;
		}

		const FCompactPoseBoneIndex CompactIndex = RequiredBones.MakeCompactPoseIndex(
			FMeshPoseBoneIndex(MeshBoneIndex));

		if (CompactIndex == FCompactPoseBoneIndex(INDEX_NONE))
		{
			UE_LOG(LogUWAnimation, Verbose,
				TEXT("FAnimNode_UWMLPose: Bone '%s' not in required bones, skipping"),
				*BoneName.ToString());
			continue;
		}

		CachedMappings.Emplace(CompactIndex, MLIndex);
	}

	// Build per-bone region mask
	BuildRegionMask(RequiredBones);

	bCacheValid = CachedMappings.Num() > 0;

	UE_LOG(LogUWAnimation, Verbose,
		TEXT("FAnimNode_UWMLPose: Cached %d bone mappings, Region=%d"),
		CachedMappings.Num(), static_cast<int32>(BodyRegion));
}

void FAnimNode_UWMLPose::Update_AnyThread(const FAnimationUpdateContext& Context)
{
	DECLARE_SCOPE_HIERARCHICAL_COUNTER_FUNC()

	Super::Update_AnyThread(Context);

	GetEvaluateGraphExposedInputs().Execute(Context);

	BasePose.Update(Context);
}

void FAnimNode_UWMLPose::Evaluate_AnyThread(FPoseContext& Output)
{
	DECLARE_SCOPE_HIERARCHICAL_COUNTER_FUNC()

	Super::Evaluate_AnyThread(Output);

	// Always evaluate the base pose first
	BasePose.Evaluate(Output);

	// Early out: no blend, no data, or cache invalid
	if (!bCacheValid || !FAnimWeight::IsRelevant(BlendWeight) || MLOutputData.Num() == 0)
	{
		return;
	}

	const FBoneContainer& RequiredBones = Output.Pose.GetBoneContainer();
	if (!RequiredBones.IsValid())
	{
		return;
	}

	// Validate ML output has enough data for all mapped joints
	const int32 RequiredMLFloats = ComputeRequiredMLFloats();
	if (MLOutputData.Num() < RequiredMLFloats)
	{
		UE_LOG(LogUWAnimation, Warning,
			TEXT("FAnimNode_UWMLPose: MLOutputData has %d floats, need at least %d. Skipping."),
			MLOutputData.Num(), RequiredMLFloats);
		return;
	}

	// Effective blend weight, clamped
	const float EffectiveBlend = FMath::Clamp(BlendWeight, 0.0f, 1.0f);

	// Apply ML rotations to each mapped bone
	for (const FCachedBoneMapping& Mapping : CachedMappings)
	{
		// Skip bones outside the active region
		if (Mapping.BoneIndex.GetInt() < BoneRegionMask.Num()
			&& !BoneRegionMask[Mapping.BoneIndex.GetInt()])
		{
			continue;
		}

		// Extract 6D rotation from ML output
		const int32 DataOffset = Mapping.MLOutputIndex * FloatsPerJoint;
		if (DataOffset + FloatsPerJoint > MLOutputData.Num())
		{
			continue;
		}

		const FQuat MLRotation = Convert6DRotationToQuat(
			MLOutputData[DataOffset + 0],
			MLOutputData[DataOffset + 1],
			MLOutputData[DataOffset + 2],
			MLOutputData[DataOffset + 3],
			MLOutputData[DataOffset + 4],
			MLOutputData[DataOffset + 5]
		);

		// Get the existing bone rotation in local space
		const FQuat& BaseRotation = Output.Pose[Mapping.BoneIndex].GetRotation();

		// Slerp blend between base animation and ML-produced rotation
		const FQuat BlendedRotation = FQuat::Slerp(BaseRotation, MLRotation, EffectiveBlend);

		// Apply blended rotation, preserving translation and scale from base pose
		FTransform& BoneTransform = Output.Pose[Mapping.BoneIndex];
		BoneTransform.SetRotation(BlendedRotation);
		BoneTransform.NormalizeRotation();
	}

	TRACE_ANIM_NODE_VALUE(Output, TEXT("Blend Weight"), BlendWeight)
	TRACE_ANIM_NODE_VALUE(Output, TEXT("ML Floats"), MLOutputData.Num())
	TRACE_ANIM_NODE_VALUE(Output, TEXT("Mapped Bones"), CachedMappings.Num())
}

void FAnimNode_UWMLPose::GatherDebugData(FNodeDebugData& DebugData)
{
	DECLARE_SCOPE_HIERARCHICAL_COUNTER_FUNC()

	TStringBuilder<256> DebugItemBuilder{
		InPlace, DebugData.GetNodeName(this),
		TEXTVIEW(": Blend=")
	};
	DebugItemBuilder.Appendf(TEXT("%.2f Region=%d Mappings=%d MLFloats=%d"),
		BlendWeight,
		static_cast<int32>(BodyRegion),
		CachedMappings.Num(),
		MLOutputData.Num());

	DebugData.AddDebugItem(FString{DebugItemBuilder});
	BasePose.GatherDebugData(DebugData.BranchFlow(1.0f));
}

// =============================================================================
// Private helpers
// =============================================================================

FQuat FAnimNode_UWMLPose::Convert6DRotationToQuat(
	float A1, float A2, float A3,
	float B1, float B2, float B3)
{
	// 6D rotation representation -> rotation matrix -> quaternion
	// Reference: "On the Continuity of Rotation Representations in Neural Networks"
	// (Zhou et al., CVPR 2019)
	//
	// Input: two 3D vectors (first two columns of a rotation matrix, pre-orthogonalization)
	// Step 1: Normalize first vector to get column X
	// Step 2: Gram-Schmidt orthogonalize second vector against X, normalize to get column Y
	// Step 3: Cross product X x Y to get column Z
	// Step 4: Assemble rotation matrix, convert to quaternion

	FVector ColX(A1, A2, A3);
	FVector ColY(B1, B2, B3);

	// Normalize X
	const float LenX = ColX.Size();
	if (LenX < SMALL_NUMBER)
	{
		return FQuat::Identity;
	}
	ColX /= LenX;

	// Gram-Schmidt orthogonalization: remove projection of Y onto X, then normalize
	const float DotYX = FVector::DotProduct(ColY, ColX);
	ColY -= DotYX * ColX;

	const float LenY = ColY.Size();
	if (LenY < SMALL_NUMBER)
	{
		return FQuat::Identity;
	}
	ColY /= LenY;

	// Z = X x Y (right-handed orthonormal frame)
	const FVector ColZ = FVector::CrossProduct(ColX, ColY);

	// Build rotation matrix from column vectors
	// UE FMatrix: M[row][col], stores axes as rows (XPlane=row0, YPlane=row1, ZPlane=row2)
	// Our rotation matrix columns: Col0=ColX, Col1=ColY, Col2=ColZ
	// So M[row][col] = Columns[col][row]
	FMatrix RotMatrix = FMatrix::Identity;
	RotMatrix.M[0][0] = ColX.X; RotMatrix.M[0][1] = ColY.X; RotMatrix.M[0][2] = ColZ.X; RotMatrix.M[0][3] = 0.0f;
	RotMatrix.M[1][0] = ColX.Y; RotMatrix.M[1][1] = ColY.Y; RotMatrix.M[1][2] = ColZ.Y; RotMatrix.M[1][3] = 0.0f;
	RotMatrix.M[2][0] = ColX.Z; RotMatrix.M[2][1] = ColY.Z; RotMatrix.M[2][2] = ColZ.Z; RotMatrix.M[2][3] = 0.0f;
	RotMatrix.M[3][0] = 0.0f;   RotMatrix.M[3][1] = 0.0f;   RotMatrix.M[3][2] = 0.0f;   RotMatrix.M[3][3] = 1.0f;

	FQuat Result(RotMatrix);
	Result.Normalize();
	return Result;
}

void FAnimNode_UWMLPose::BuildRegionMask(const FBoneContainer& RequiredBones)
{
	const int32 NumBones = RequiredBones.GetCompactPoseNumBones();
	BoneRegionMask.SetNumZeroed(NumBones);

	if (BodyRegion == EUWAnimBodyRegion::FullBody)
	{
		// All bones included in full body mode
		for (int32 i = 0; i < NumBones; ++i)
		{
			BoneRegionMask[i] = true;
		}
		return;
	}

	const TArray<FName>& RootBones =
		(BodyRegion == EUWAnimBodyRegion::UpperBody) ? UpperBodyRoots : LowerBodyRoots;

	// For each bone in the compact pose, walk up the hierarchy to determine
	// whether it belongs to the subtree of any region root bone
	for (FCompactPoseBoneIndex BoneIdx(0); BoneIdx < FCompactPoseBoneIndex(NumBones); ++BoneIdx)
	{
		BoneRegionMask[BoneIdx.GetInt()] = IsBoneInSubtree(RequiredBones, BoneIdx, RootBones);
	}

	if (UE_LOG_ACTIVE(LogUWAnimation, Verbose))
	{
		int32 ActiveCount = 0;
		for (bool b : BoneRegionMask)
		{
			if (b) { ++ActiveCount; }
		}
		UE_LOG(LogUWAnimation, Verbose,
			TEXT("FAnimNode_UWMLPose: Region mask: %d of %d bones active for region %d"),
			ActiveCount, NumBones, static_cast<int32>(BodyRegion));
	}
}

bool FAnimNode_UWMLPose::IsBoneInSubtree(
	const FBoneContainer& RequiredBones,
	FCompactPoseBoneIndex BoneIndex,
	const TArray<FName>& RootNames) const
{
	const FReferenceSkeleton& RefSkeleton = RequiredBones.GetReferenceSkeleton();

	// Walk up the bone hierarchy from BoneIndex toward the skeleton root.
	// If any ancestor (including the bone itself) matches a root name, the bone is in the subtree.
	FCompactPoseBoneIndex Current = BoneIndex;

	while (Current.GetInt() != INDEX_NONE)
	{
		const FMeshPoseBoneIndex MeshIndex = RequiredBones.MakeMeshPoseIndex(Current);
		const FName BoneName = RefSkeleton.GetBoneName(MeshIndex.GetInt());

		if (RootNames.Contains(BoneName))
		{
			return true;
		}

		Current = RequiredBones.GetParentBoneIndex(Current);
	}

	return false;
}

int32 FAnimNode_UWMLPose::ComputeRequiredMLFloats() const
{
	int32 MaxRequired = 0;
	for (const FCachedBoneMapping& Mapping : CachedMappings)
	{
		const int32 EndFloat = (Mapping.MLOutputIndex + 1) * FloatsPerJoint;
		if (EndFloat > MaxRequired)
		{
			MaxRequired = EndFloat;
		}
	}
	return MaxRequired;
}
