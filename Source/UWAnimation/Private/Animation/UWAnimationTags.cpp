// Copyright NALWorlds Team. All Rights Reserved.

#include "Animation/UWAnimationTags.h"

namespace UWTags
{
	// ===== Animation Styles =====
	UE_DEFINE_GAMEPLAY_TAG(Anim_Style_Neutral,    "UW.Anim.Style.Neutral");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Style_Confident,  "UW.Anim.Style.Confident");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Style_Nervous,    "UW.Anim.Style.Nervous");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Style_Aggressive, "UW.Anim.Style.Aggressive");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Style_Sneaky,     "UW.Anim.Style.Sneaky");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Style_Tired,      "UW.Anim.Style.Tired");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Style_Drunk,      "UW.Anim.Style.Drunk");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Style_Proud,      "UW.Anim.Style.Proud");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Style_Sad,        "UW.Anim.Style.Sad");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Style_Happy,      "UW.Anim.Style.Happy");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Style_Fearful,    "UW.Anim.Style.Fearful");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Style_Military,   "UW.Anim.Style.Military");

	// ===== Animation Layers =====
	UE_DEFINE_GAMEPLAY_TAG(Anim_Layer_FullBody,  "UW.Anim.Layer.FullBody");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Layer_UpperBody, "UW.Anim.Layer.UpperBody");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Layer_LowerBody, "UW.Anim.Layer.LowerBody");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Layer_Face,      "UW.Anim.Layer.Face");

	// ===== Animation Source =====
	UE_DEFINE_GAMEPLAY_TAG(Anim_Source_MotionMatching, "UW.Anim.Source.MotionMatching");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Source_MLStreaming,    "UW.Anim.Source.MLStreaming");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Source_MLGenerated,    "UW.Anim.Source.MLGenerated");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Source_Montage,        "UW.Anim.Source.Montage");

	// ===== Interaction Montage Types =====
	UE_DEFINE_GAMEPLAY_TAG(Anim_Interact_Sit,    "UW.Anim.Interact.Sit");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Interact_Grab,   "UW.Anim.Interact.Grab");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Interact_Push,   "UW.Anim.Interact.Push");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Interact_Strike, "UW.Anim.Interact.Strike");
	UE_DEFINE_GAMEPLAY_TAG(Anim_Interact_Use,    "UW.Anim.Interact.Use");
}
