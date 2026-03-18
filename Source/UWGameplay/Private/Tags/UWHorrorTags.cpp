// Copyright NALWorlds Team. All Rights Reserved.

#include "Tags/UWHorrorTags.h"

namespace UWTags
{
	// Tension Phase Tags
	UE_DEFINE_GAMEPLAY_TAG(Tension_Calm, "UW.Tension.Calm");
	UE_DEFINE_GAMEPLAY_TAG(Tension_BuildUp, "UW.Tension.BuildUp");
	UE_DEFINE_GAMEPLAY_TAG(Tension_Peak, "UW.Tension.Peak");
	UE_DEFINE_GAMEPLAY_TAG(Tension_Sustain, "UW.Tension.Sustain");
	UE_DEFINE_GAMEPLAY_TAG(Tension_Fade, "UW.Tension.Fade");

	// Horror Evidence Tags
	UE_DEFINE_GAMEPLAY_TAG(Evidence_EMF, "UW.Evidence.EMF");
	UE_DEFINE_GAMEPLAY_TAG(Evidence_Temperature, "UW.Evidence.Temperature");
	UE_DEFINE_GAMEPLAY_TAG(Evidence_Fingerprints, "UW.Evidence.Fingerprints");
	UE_DEFINE_GAMEPLAY_TAG(Evidence_Audio, "UW.Evidence.Audio");
	UE_DEFINE_GAMEPLAY_TAG(Evidence_Visual, "UW.Evidence.Visual");
	UE_DEFINE_GAMEPLAY_TAG(Evidence_Writing, "UW.Evidence.Writing");
	UE_DEFINE_GAMEPLAY_TAG(Evidence_DOTS, "UW.Evidence.DOTS");

	// Horror AI State Tags
	UE_DEFINE_GAMEPLAY_TAG(HorrorAI_Idle, "UW.HorrorAI.Idle");
	UE_DEFINE_GAMEPLAY_TAG(HorrorAI_Patrol, "UW.HorrorAI.Patrol");
	UE_DEFINE_GAMEPLAY_TAG(HorrorAI_Investigate, "UW.HorrorAI.Investigate");
	UE_DEFINE_GAMEPLAY_TAG(HorrorAI_Chase, "UW.HorrorAI.Chase");
	UE_DEFINE_GAMEPLAY_TAG(HorrorAI_Search, "UW.HorrorAI.Search");
	UE_DEFINE_GAMEPLAY_TAG(HorrorAI_Retreat, "UW.HorrorAI.Retreat");
	UE_DEFINE_GAMEPLAY_TAG(HorrorAI_Backstage, "UW.HorrorAI.Backstage");
	UE_DEFINE_GAMEPLAY_TAG(HorrorAI_Hunt, "UW.HorrorAI.Hunt");

	// Darkness Level Tags
	UE_DEFINE_GAMEPLAY_TAG(Darkness_Bright, "UW.Darkness.Bright");
	UE_DEFINE_GAMEPLAY_TAG(Darkness_Dim, "UW.Darkness.Dim");
	UE_DEFINE_GAMEPLAY_TAG(Darkness_Dark, "UW.Darkness.Dark");
	UE_DEFINE_GAMEPLAY_TAG(Darkness_PitchBlack, "UW.Darkness.PitchBlack");

	// Horror Threat Type Tags
	UE_DEFINE_GAMEPLAY_TAG(Threat_Ghost, "UW.Threat.Ghost");
	UE_DEFINE_GAMEPLAY_TAG(Threat_Monster, "UW.Threat.Monster");
	UE_DEFINE_GAMEPLAY_TAG(Threat_Stalker, "UW.Threat.Stalker");
	UE_DEFINE_GAMEPLAY_TAG(Threat_Environmental, "UW.Threat.Environmental");
	UE_DEFINE_GAMEPLAY_TAG(Threat_Psychological, "UW.Threat.Psychological");
}
