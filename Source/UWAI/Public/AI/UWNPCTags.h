// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWNPCTags — NPC-specific gameplay tags for roles, signals, conditions, and actions.
 *
 * Follows the UW.AI.* prefix convention from UWGameplayTags.h.
 * Tags declared here live in the UWAI module (UWAI_API export).
 */
namespace UWTags
{
	// ========== NPC Roles (UW.AI.NPC.*) ==========
	extern UWAI_API FNativeGameplayTag AI_NPC_Guard;
	extern UWAI_API FNativeGameplayTag AI_NPC_Sniper;
	extern UWAI_API FNativeGameplayTag AI_NPC_Tank;
	extern UWAI_API FNativeGameplayTag AI_NPC_Flanker;
	extern UWAI_API FNativeGameplayTag AI_NPC_Healer;
	extern UWAI_API FNativeGameplayTag AI_NPC_Scout;
	extern UWAI_API FNativeGameplayTag AI_NPC_Creature;
	extern UWAI_API FNativeGameplayTag AI_NPC_Predator;
	extern UWAI_API FNativeGameplayTag AI_NPC_Boss;

	// ========== AI Signals (UW.AI.Signal.* — NPC-to-NPC communication) ==========
	extern UWAI_API FNativeGameplayTag AI_Signal_ThreatDetected;
	extern UWAI_API FNativeGameplayTag AI_Signal_CallForHelp;
	extern UWAI_API FNativeGameplayTag AI_Signal_TargetDown;
	extern UWAI_API FNativeGameplayTag AI_Signal_Retreat;
	extern UWAI_API FNativeGameplayTag AI_Signal_FormUp;
	extern UWAI_API FNativeGameplayTag AI_Signal_ResourceFound;
	extern UWAI_API FNativeGameplayTag AI_Signal_DangerArea;
	extern UWAI_API FNativeGameplayTag AI_Signal_LeaderDown;
	extern UWAI_API FNativeGameplayTag AI_Signal_BossPhaseChanged;

	// ========== NPC Condition Tags (UW.AI.State.* — for AffordanceRule + RPAI) ==========
	extern UWAI_API FNativeGameplayTag AI_State_Combat;
	extern UWAI_API FNativeGameplayTag AI_State_Unarmed;
	extern UWAI_API FNativeGameplayTag AI_State_LowHealth;
	extern UWAI_API FNativeGameplayTag AI_State_UnderFire;
	extern UWAI_API FNativeGameplayTag AI_State_Stealth;

	// ========== RPAI Action Tags (UW.AI.Action.* — for new combat tasks) ==========
	extern UWAI_API FNativeGameplayTag AI_Action_MeleeAttack;
	extern UWAI_API FNativeGameplayTag AI_Action_RangedAttack;
	extern UWAI_API FNativeGameplayTag AI_Action_FindCover;
	extern UWAI_API FNativeGameplayTag AI_Action_UseAbility;
	extern UWAI_API FNativeGameplayTag AI_Action_HealAlly;
	extern UWAI_API FNativeGameplayTag AI_Action_CallForHelp;
	extern UWAI_API FNativeGameplayTag AI_Action_FormGroup;
	extern UWAI_API FNativeGameplayTag AI_Action_GuardArea;
	extern UWAI_API FNativeGameplayTag AI_Action_Wander;
	extern UWAI_API FNativeGameplayTag AI_Action_CoverShoot;
	extern UWAI_API FNativeGameplayTag AI_Action_UseEnvironmentObject;
	extern UWAI_API FNativeGameplayTag AI_Action_GrabAndUse;
	extern UWAI_API FNativeGameplayTag AI_Action_ThrowAtTarget;
}
