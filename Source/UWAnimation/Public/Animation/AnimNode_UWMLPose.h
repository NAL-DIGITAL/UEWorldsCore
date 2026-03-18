// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNodeBase.h"
#include "BoneContainer.h"
#include "AnimNode_UWMLPose.generated.h"

/**
 * EUWAnimBodyRegion — which body region ML pose applies to.
 */
UENUM(BlueprintType)
enum class EUWAnimBodyRegion : uint8
{
	FullBody    UMETA(DisplayName = "Full Body"),
	UpperBody   UMETA(DisplayName = "Upper Body (spine_01 and above)"),
	LowerBody   UMETA(DisplayName = "Lower Body (pelvis and below)")
};

/**
 * FAnimNode_UWMLPose — AnimGraph node that applies ML model output to skeleton.
 *
 * Takes raw float array output from NNE inference (joint rotations encoded as
 * 6D rotation representation: two 3D vectors per joint) and applies them to
 * the skeleton, blending with existing base animation.
 *
 * 6D rotation format (Zhou et al. "On the Continuity of Rotation Representations"):
 *   Each joint = 6 floats = two column vectors of a rotation matrix.
 *   The third column is reconstructed via cross product + orthogonalization.
 *   This avoids gimbal lock and singularity issues of Euler/quaternion output.
 *
 * Supports partial body application via BodyRegion.
 *
 * Typical setup:
 *   UUWNNEInferenceComponent runs ML model -> outputs float array
 *   AnimBP reads GetOutputData() into MLOutputData pin
 *   This node applies those rotations to the skeleton bones
 */
USTRUCT(BlueprintInternalUseOnly)
struct UWANIMATION_API FAnimNode_UWMLPose : public FAnimNode_Base
{
	GENERATED_USTRUCT_BODY()

	// ===== Inputs =====

	/** Base animation pose to blend with */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Links")
	FPoseLink BasePose;

	/** Raw ML model output (6 floats per joint: 6D rotation representation) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ML", meta = (PinShownByDefault))
	TArray<float> MLOutputData;

	/** Blend weight: 0 = pure base pose, 1 = pure ML pose */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ML", meta = (PinShownByDefault, ClampMin = "0.0", ClampMax = "1.0"))
	float BlendWeight = 1.0f;

	/** Which body region the ML pose applies to */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ML", meta = (PinShownByDefault))
	EUWAnimBodyRegion BodyRegion = EUWAnimBodyRegion::FullBody;

	// ===== Configuration =====

	/**
	 * Maps skeleton bone names to ML output joint indices.
	 * Index i means the rotation starts at MLOutputData[i * 6].
	 * Must be configured to match your ML model's joint ordering.
	 */
	UPROPERTY(EditAnywhere, Category = "ML|Mapping")
	TMap<FName, int32> JointMapping;

	/**
	 * Root bone names for upper body region.
	 * Bones at or above these roots are considered upper body.
	 * Default: spine_01. All children of these bones are included.
	 */
	UPROPERTY(EditAnywhere, Category = "ML|Region")
	TArray<FName> UpperBodyRoots = { FName(TEXT("spine_01")) };

	/**
	 * Root bone names for lower body region.
	 * Bones at or below these roots are considered lower body.
	 * Default: pelvis. All children of these bones are included.
	 */
	UPROPERTY(EditAnywhere, Category = "ML|Region")
	TArray<FName> LowerBodyRoots = { FName(TEXT("pelvis")) };

	// ===== FAnimNode_Base interface =====

	virtual void Initialize_AnyThread(const FAnimationInitializeContext& Context) override;
	virtual void CacheBones_AnyThread(const FAnimationCacheBonesContext& Context) override;
	virtual void Update_AnyThread(const FAnimationUpdateContext& Context) override;
	virtual void Evaluate_AnyThread(FPoseContext& Output) override;
	virtual void GatherDebugData(FNodeDebugData& DebugData) override;

	FAnimNode_UWMLPose();

private:
	// ===== Cached data (populated in CacheBones) =====

	/** Resolved bone index for each entry in JointMapping. Parallel arrays. */
	struct FCachedBoneMapping
	{
		FCompactPoseBoneIndex BoneIndex;
		int32 MLOutputIndex;

		FCachedBoneMapping() : BoneIndex(INDEX_NONE), MLOutputIndex(INDEX_NONE) {}
		FCachedBoneMapping(FCompactPoseBoneIndex InBone, int32 InML) : BoneIndex(InBone), MLOutputIndex(InML) {}
	};

	TArray<FCachedBoneMapping> CachedMappings;

	/** Per-bone flag: does this bone belong to the active region? Indexed by CompactPoseBoneIndex. */
	TArray<bool> BoneRegionMask;

	/** Whether cached data is valid */
	bool bCacheValid = false;

	// ===== Internal helpers =====

	/**
	 * Convert 6D rotation representation to FQuat.
	 * Takes two 3D vectors (6 floats), orthogonalizes via Gram-Schmidt,
	 * reconstructs rotation matrix, converts to quaternion.
	 */
	static FQuat Convert6DRotationToQuat(float A1, float A2, float A3, float B1, float B2, float B3);

	/** Build the region mask for the given skeleton and body region. */
	void BuildRegionMask(const FBoneContainer& RequiredBones);

	/** Check if a bone is a child of any bone in the RootNames list. */
	bool IsBoneInSubtree(const FBoneContainer& RequiredBones, FCompactPoseBoneIndex BoneIndex, const TArray<FName>& RootNames) const;

	/** Compute the minimum number of floats required in MLOutputData for all cached mappings. */
	int32 ComputeRequiredMLFloats() const;
};
