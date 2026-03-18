// Copyright NALWorlds Team. All Rights Reserved.

#include "Animation/UWRetargetingConfig.h"
#include "UWAnimationModule.h"

// =============================================================================
// UUWRetargetingConfig
// =============================================================================

const FUWRetargetingPreset* UUWRetargetingConfig::FindPreset(FName Name) const
{
	for (const FUWRetargetingPreset& Preset : Presets)
	{
		if (Preset.PresetName == Name)
		{
			return &Preset;
		}
	}

	UE_LOG(LogUWAnimation, Verbose,
		TEXT("UUWRetargetingConfig::FindPreset — preset '%s' not found (%d presets available)."),
		*Name.ToString(), Presets.Num());

	return nullptr;
}

const FUWRetargetingPreset* UUWRetargetingConfig::FindDefaultPreset() const
{
	if (DefaultPresetName.IsNone())
	{
		UE_LOG(LogUWAnimation, Warning,
			TEXT("UUWRetargetingConfig::FindDefaultPreset — DefaultPresetName is not set."));
		return nullptr;
	}

	return FindPreset(DefaultPresetName);
}

bool UUWRetargetingConfig::BP_FindPreset(FName Name, FUWRetargetingPreset& OutPreset) const
{
	if (const FUWRetargetingPreset* Found = FindPreset(Name))
	{
		OutPreset = *Found;
		return true;
	}
	return false;
}

bool UUWRetargetingConfig::BP_FindDefaultPreset(FUWRetargetingPreset& OutPreset) const
{
	if (const FUWRetargetingPreset* Found = FindDefaultPreset())
	{
		OutPreset = *Found;
		return true;
	}
	return false;
}

// =============================================================================
// Static: Default SMPL → ALS preset (22 joints)
// =============================================================================

FUWRetargetingPreset UUWRetargetingConfig::CreateDefaultSMPLToALS()
{
	FUWRetargetingPreset Preset;
	Preset.PresetName = FName(TEXT("SMPL_to_ALS"));
	Preset.ScaleFactor = FVector::OneVector;
	Preset.bConvertCoordinateSystem = true;

	// Reserve space for all 22 joints
	Preset.BoneMappings.Reserve(22);

	// Helper lambda to add a mapping with default rotation offset and full blend weight
	auto AddMapping = [&Preset](const TCHAR* SourceName, const TCHAR* TargetName, int32 MLIndex)
	{
		FUWBoneMapping Mapping;
		Mapping.SourceBoneName = FName(SourceName);
		Mapping.TargetBoneName = FName(TargetName);
		Mapping.MLOutputIndex  = MLIndex;
		Mapping.RotationOffset = FRotator::ZeroRotator;
		Mapping.BlendWeight    = 1.0f;
		Preset.BoneMappings.Add(Mapping);
	};

	//  SMPL Joint        →  ALS Bone        →  ML Index
	//  ──────────────────────────────────────────────────
	AddMapping(TEXT("pelvis"),          TEXT("pelvis"),       0);
	AddMapping(TEXT("spine1"),          TEXT("spine_01"),     1);
	AddMapping(TEXT("spine2"),          TEXT("spine_02"),     2);
	AddMapping(TEXT("spine3"),          TEXT("spine_03"),     3);
	AddMapping(TEXT("neck"),            TEXT("neck_01"),      4);
	AddMapping(TEXT("head"),            TEXT("head"),         5);
	AddMapping(TEXT("left_collar"),     TEXT("clavicle_l"),   6);
	AddMapping(TEXT("right_collar"),    TEXT("clavicle_r"),   7);
	AddMapping(TEXT("left_shoulder"),   TEXT("upperarm_l"),   8);
	AddMapping(TEXT("right_shoulder"),  TEXT("upperarm_r"),   9);
	AddMapping(TEXT("left_elbow"),      TEXT("lowerarm_l"),  10);
	AddMapping(TEXT("right_elbow"),     TEXT("lowerarm_r"),  11);
	AddMapping(TEXT("left_wrist"),      TEXT("hand_l"),      12);
	AddMapping(TEXT("right_wrist"),     TEXT("hand_r"),      13);
	AddMapping(TEXT("left_hip"),        TEXT("thigh_l"),     14);
	AddMapping(TEXT("right_hip"),       TEXT("thigh_r"),     15);
	AddMapping(TEXT("left_knee"),       TEXT("calf_l"),      16);
	AddMapping(TEXT("right_knee"),      TEXT("calf_r"),      17);
	AddMapping(TEXT("left_ankle"),      TEXT("foot_l"),      18);
	AddMapping(TEXT("right_ankle"),     TEXT("foot_r"),      19);
	AddMapping(TEXT("left_foot"),       TEXT("ik_foot_l"),   20);
	AddMapping(TEXT("right_foot"),      TEXT("ik_foot_r"),   21);

	return Preset;
}
