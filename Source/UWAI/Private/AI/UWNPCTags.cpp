// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWNPCTags.h"

namespace UWTags
{
	// NPC Roles
	UE_DEFINE_GAMEPLAY_TAG(AI_NPC_Guard, "UW.AI.NPC.Guard");
	UE_DEFINE_GAMEPLAY_TAG(AI_NPC_Sniper, "UW.AI.NPC.Sniper");
	UE_DEFINE_GAMEPLAY_TAG(AI_NPC_Tank, "UW.AI.NPC.Tank");
	UE_DEFINE_GAMEPLAY_TAG(AI_NPC_Flanker, "UW.AI.NPC.Flanker");
	UE_DEFINE_GAMEPLAY_TAG(AI_NPC_Healer, "UW.AI.NPC.Healer");
	UE_DEFINE_GAMEPLAY_TAG(AI_NPC_Scout, "UW.AI.NPC.Scout");
	UE_DEFINE_GAMEPLAY_TAG(AI_NPC_Creature, "UW.AI.NPC.Creature");
	UE_DEFINE_GAMEPLAY_TAG(AI_NPC_Predator, "UW.AI.NPC.Predator");
	UE_DEFINE_GAMEPLAY_TAG(AI_NPC_Boss, "UW.AI.NPC.Boss");

	// AI Signals
	UE_DEFINE_GAMEPLAY_TAG(AI_Signal_ThreatDetected, "UW.AI.Signal.ThreatDetected");
	UE_DEFINE_GAMEPLAY_TAG(AI_Signal_CallForHelp, "UW.AI.Signal.CallForHelp");
	UE_DEFINE_GAMEPLAY_TAG(AI_Signal_TargetDown, "UW.AI.Signal.TargetDown");
	UE_DEFINE_GAMEPLAY_TAG(AI_Signal_Retreat, "UW.AI.Signal.Retreat");
	UE_DEFINE_GAMEPLAY_TAG(AI_Signal_FormUp, "UW.AI.Signal.FormUp");
	UE_DEFINE_GAMEPLAY_TAG(AI_Signal_ResourceFound, "UW.AI.Signal.ResourceFound");
	UE_DEFINE_GAMEPLAY_TAG(AI_Signal_DangerArea, "UW.AI.Signal.DangerArea");
	UE_DEFINE_GAMEPLAY_TAG(AI_Signal_LeaderDown, "UW.AI.Signal.LeaderDown");
	UE_DEFINE_GAMEPLAY_TAG(AI_Signal_BossPhaseChanged, "UW.AI.Signal.BossPhaseChanged");

	// NPC Condition Tags
	UE_DEFINE_GAMEPLAY_TAG(AI_State_Combat, "UW.AI.State.Combat");
	UE_DEFINE_GAMEPLAY_TAG(AI_State_Unarmed, "UW.AI.State.Unarmed");
	UE_DEFINE_GAMEPLAY_TAG(AI_State_LowHealth, "UW.AI.State.LowHealth");
	UE_DEFINE_GAMEPLAY_TAG(AI_State_UnderFire, "UW.AI.State.UnderFire");
	UE_DEFINE_GAMEPLAY_TAG(AI_State_Stealth, "UW.AI.State.Stealth");

	// RPAI Action Tags
	UE_DEFINE_GAMEPLAY_TAG(AI_Action_MeleeAttack, "UW.AI.Action.MeleeAttack");
	UE_DEFINE_GAMEPLAY_TAG(AI_Action_RangedAttack, "UW.AI.Action.RangedAttack");
	UE_DEFINE_GAMEPLAY_TAG(AI_Action_FindCover, "UW.AI.Action.FindCover");
	UE_DEFINE_GAMEPLAY_TAG(AI_Action_UseAbility, "UW.AI.Action.UseAbility");
	UE_DEFINE_GAMEPLAY_TAG(AI_Action_HealAlly, "UW.AI.Action.HealAlly");
	UE_DEFINE_GAMEPLAY_TAG(AI_Action_CallForHelp, "UW.AI.Action.CallForHelp");
	UE_DEFINE_GAMEPLAY_TAG(AI_Action_FormGroup, "UW.AI.Action.FormGroup");
	UE_DEFINE_GAMEPLAY_TAG(AI_Action_GuardArea, "UW.AI.Action.GuardArea");
	UE_DEFINE_GAMEPLAY_TAG(AI_Action_Wander, "UW.AI.Action.Wander");
	UE_DEFINE_GAMEPLAY_TAG(AI_Action_CoverShoot, "UW.AI.Action.CoverShoot");
	UE_DEFINE_GAMEPLAY_TAG(AI_Action_UseEnvironmentObject, "UW.AI.Action.UseEnvironmentObject");
	UE_DEFINE_GAMEPLAY_TAG(AI_Action_GrabAndUse, "UW.AI.Action.GrabAndUse");
	UE_DEFINE_GAMEPLAY_TAG(AI_Action_ThrowAtTarget, "UW.AI.Action.ThrowAtTarget");
}
