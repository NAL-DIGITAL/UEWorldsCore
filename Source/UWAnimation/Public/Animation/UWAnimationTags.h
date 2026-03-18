// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * Animation gameplay tags for the UWAnimation module.
 *
 * Tags control animation style selection, ML model routing,
 * and interaction montage lookup.
 *
 * Usage: #include "Animation/UWAnimationTags.h" then UWTags::Anim_Style_Neutral etc.
 */
namespace UWTags
{
	// ===== Animation Styles (for Motion Matching / ML selection) =====
	// These map from personality profiles to locomotion styles.

	extern UWANIMATION_API FNativeGameplayTag Anim_Style_Neutral;
	extern UWANIMATION_API FNativeGameplayTag Anim_Style_Confident;
	extern UWANIMATION_API FNativeGameplayTag Anim_Style_Nervous;
	extern UWANIMATION_API FNativeGameplayTag Anim_Style_Aggressive;
	extern UWANIMATION_API FNativeGameplayTag Anim_Style_Sneaky;
	extern UWANIMATION_API FNativeGameplayTag Anim_Style_Tired;
	extern UWANIMATION_API FNativeGameplayTag Anim_Style_Drunk;
	extern UWANIMATION_API FNativeGameplayTag Anim_Style_Proud;
	extern UWANIMATION_API FNativeGameplayTag Anim_Style_Sad;
	extern UWANIMATION_API FNativeGameplayTag Anim_Style_Happy;
	extern UWANIMATION_API FNativeGameplayTag Anim_Style_Fearful;
	extern UWANIMATION_API FNativeGameplayTag Anim_Style_Military;

	// ===== Animation Layers =====
	extern UWANIMATION_API FNativeGameplayTag Anim_Layer_FullBody;
	extern UWANIMATION_API FNativeGameplayTag Anim_Layer_UpperBody;
	extern UWANIMATION_API FNativeGameplayTag Anim_Layer_LowerBody;
	extern UWANIMATION_API FNativeGameplayTag Anim_Layer_Face;

	// ===== Animation Source (which layer generated this) =====
	extern UWANIMATION_API FNativeGameplayTag Anim_Source_MotionMatching;
	extern UWANIMATION_API FNativeGameplayTag Anim_Source_MLStreaming;
	extern UWANIMATION_API FNativeGameplayTag Anim_Source_MLGenerated;
	extern UWANIMATION_API FNativeGameplayTag Anim_Source_Montage;

	// ===== Interaction Montage Types =====
	extern UWANIMATION_API FNativeGameplayTag Anim_Interact_Sit;
	extern UWANIMATION_API FNativeGameplayTag Anim_Interact_Grab;
	extern UWANIMATION_API FNativeGameplayTag Anim_Interact_Push;
	extern UWANIMATION_API FNativeGameplayTag Anim_Interact_Strike;
	extern UWANIMATION_API FNativeGameplayTag Anim_Interact_Use;
}
