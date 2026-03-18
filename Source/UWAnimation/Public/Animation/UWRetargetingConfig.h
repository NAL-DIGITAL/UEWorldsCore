// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UWRetargetingConfig.generated.h"

// ─────────────────────────────────────────────────────────────
// EUWRotationFormat — ML model rotation output representation
// ─────────────────────────────────────────────────────────────

/**
 * Rotation format used by the ML model's output layer.
 * Determines how many floats per joint are needed and how to
 * convert them to UE FQuat/FRotator.
 */
UENUM(BlueprintType)
enum class EUWRotationFormat : uint8
{
	/** 6D continuous representation (Zhou et al. 2019). 6 floats per joint. */
	SixD          UMETA(DisplayName = "6D Continuous (Zhou et al.)"),

	/** Quaternion (wxyz or xyzw convention). 4 floats per joint. */
	Quaternion    UMETA(DisplayName = "Quaternion"),

	/** Euler angles (XYZ or ZYX convention). 3 floats per joint. */
	EulerAngles   UMETA(DisplayName = "Euler Angles"),

	/** Axis-angle (axis * angle). 3 floats per joint. */
	AxisAngle     UMETA(DisplayName = "Axis-Angle")
};

// ─────────────────────────────────────────────────────────────
// FUWMLOutputFormat — describes the shape of ML model output
// ─────────────────────────────────────────────────────────────

/**
 * Describes the output tensor layout of an ML animation model.
 * Used to correctly parse the flat float array returned by NNE inference
 * into per-joint rotations and optional root motion data.
 */
USTRUCT(BlueprintType)
struct UWANIMATION_API FUWMLOutputFormat
{
	GENERATED_BODY()

	/** Number of joints in the model output */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|ML", meta = (ClampMin = 1))
	int32 NumJoints = 22;

	/** Rotation representation format used by the model */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|ML")
	EUWRotationFormat RotationFormat = EUWRotationFormat::SixD;

	/** Whether the output includes 3 floats for root world-space position */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|ML")
	bool bHasRootPosition = false;

	/** Whether the output includes 3 floats for root velocity */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|ML")
	bool bHasRootVelocity = false;

	/**
	 * Number of floats per joint based on the rotation format.
	 * SixD=6, Quaternion=4, EulerAngles=3, AxisAngle=3.
	 */
	int32 FloatsPerJoint() const
	{
		switch (RotationFormat)
		{
		case EUWRotationFormat::SixD:        return 6;
		case EUWRotationFormat::Quaternion:   return 4;
		case EUWRotationFormat::EulerAngles:  return 3;
		case EUWRotationFormat::AxisAngle:    return 3;
		default:                              return 6;
		}
	}

	/**
	 * Total number of floats in the model output tensor.
	 * = NumJoints * FloatsPerJoint + (bHasRootPosition ? 3 : 0) + (bHasRootVelocity ? 3 : 0)
	 */
	int32 TotalOutputSize() const
	{
		int32 Size = NumJoints * FloatsPerJoint();
		if (bHasRootPosition) { Size += 3; }
		if (bHasRootVelocity) { Size += 3; }
		return Size;
	}
};

// ─────────────────────────────────────────────────────────────
// FUWBoneMapping — single source→target bone mapping entry
// ─────────────────────────────────────────────────────────────

/**
 * Maps one joint from an ML model's skeleton to a bone in the
 * UE target skeleton (e.g., SMPL "left_shoulder" → ALS "upperarm_l").
 */
USTRUCT(BlueprintType)
struct UWANIMATION_API FUWBoneMapping
{
	GENERATED_BODY()

	/** Bone name in the ML model's skeleton (e.g., SMPL joint name "left_shoulder") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Retargeting")
	FName SourceBoneName;

	/** Bone name in the UE target skeleton (e.g., ALS "upperarm_l") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Retargeting")
	FName TargetBoneName;

	/** Index in the ML output array — which slot this joint occupies */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Retargeting", meta = (ClampMin = 0))
	int32 MLOutputIndex = 0;

	/** Static rotation offset applied after retargeting (corrects rest-pose differences) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Retargeting")
	FRotator RotationOffset = FRotator::ZeroRotator;

	/** Per-bone blend weight multiplier (0 = ignore this bone, 1 = full influence) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Retargeting", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float BlendWeight = 1.0f;
};

// ─────────────────────────────────────────────────────────────
// FUWRetargetingPreset — named collection of bone mappings
// ─────────────────────────────────────────────────────────────

/**
 * A named retargeting preset that defines the complete bone mapping
 * between an ML model's skeleton and a UE target skeleton.
 *
 * Examples: "SMPL_to_ALS", "HumanML3D_to_ALS", "Mixamo_to_ALS"
 */
USTRUCT(BlueprintType)
struct UWANIMATION_API FUWRetargetingPreset
{
	GENERATED_BODY()

	/** Human-readable preset name (e.g., "SMPL_to_ALS") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Retargeting")
	FName PresetName;

	/** All source→target bone mappings for this preset */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Retargeting")
	TArray<FUWBoneMapping> BoneMappings;

	/** Global scale adjustment (ML model space → UE space) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Retargeting")
	FVector ScaleFactor = FVector::OneVector;

	/**
	 * Whether to convert between coordinate systems (e.g., right-hand → left-hand).
	 * Most ML models (SMPL, HumanML3D) use a right-handed coordinate system,
	 * while UE uses left-handed. Enable this to negate the appropriate axis.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Retargeting")
	bool bConvertCoordinateSystem = true;
};

// ─────────────────────────────────────────────────────────────
// UUWRetargetingConfig — data asset holding retargeting presets
// ─────────────────────────────────────────────────────────────

/**
 * Data asset that stores retargeting presets for converting ML model
 * output (e.g., SMPL, HumanML3D) to UE skeleton bone rotations.
 *
 * Create instances in the editor for different ML model → skeleton
 * combinations, or use the built-in CreateDefaultSMPLToALS() preset
 * for the standard 22-joint SMPL → ALS mapping.
 *
 * Usage:
 *   - Assign to animation components that consume ML output
 *   - FindPreset() looks up a preset by name
 *   - DefaultPresetName determines which preset is used when none is specified
 */
UCLASS(BlueprintType)
class UWANIMATION_API UUWRetargetingConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** All retargeting presets stored in this config */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Retargeting")
	TArray<FUWRetargetingPreset> Presets;

	/** Which preset to use by default (must match a PresetName in Presets) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Retargeting")
	FName DefaultPresetName;

	/**
	 * Find a preset by name (C++ API — returns pointer).
	 * @param Name Preset name to search for.
	 * @return Pointer to the preset, or nullptr if not found.
	 */
	const FUWRetargetingPreset* FindPreset(FName Name) const;

	/**
	 * Find the default preset (C++ API — returns pointer).
	 * @return Pointer to the default preset, or nullptr if not configured or not found.
	 */
	const FUWRetargetingPreset* FindDefaultPreset() const;

	/** Blueprint-friendly preset lookup. Returns true if found. */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|Retargeting", meta = (DisplayName = "Find Preset"))
	bool BP_FindPreset(FName Name, FUWRetargetingPreset& OutPreset) const;

	/** Blueprint-friendly default preset lookup. Returns true if found. */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|Retargeting", meta = (DisplayName = "Find Default Preset"))
	bool BP_FindDefaultPreset(FUWRetargetingPreset& OutPreset) const;

	/**
	 * Create the standard 22-joint SMPL → ALS bone mapping preset.
	 * Maps SMPL joint names (pelvis, spine1, left_shoulder, etc.) to
	 * UE ALS skeleton bone names (pelvis, spine_01, upperarm_l, etc.).
	 *
	 * @return A fully populated FUWRetargetingPreset ready to use.
	 */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|Retargeting")
	static FUWRetargetingPreset CreateDefaultSMPLToALS();
};
