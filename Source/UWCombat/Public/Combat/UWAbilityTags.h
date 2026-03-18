// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWAbilityTags — Tags for GAS abilities, effects, status conditions, and combat attributes.
 * Used by UUWAbilitySystemComponent, UUWGameplayAbility, and combat/status systems.
 */
namespace UWTags
{
	// ========== Ability Categories ==========
	extern UWCOMBAT_API FNativeGameplayTag Ability_Melee;
	extern UWCOMBAT_API FNativeGameplayTag Ability_Ranged;
	extern UWCOMBAT_API FNativeGameplayTag Ability_Magic;
	extern UWCOMBAT_API FNativeGameplayTag Ability_Support;
	extern UWCOMBAT_API FNativeGameplayTag Ability_Ultimate;
	extern UWCOMBAT_API FNativeGameplayTag Ability_Passive;
	extern UWCOMBAT_API FNativeGameplayTag Ability_Movement;
	extern UWCOMBAT_API FNativeGameplayTag Ability_Utility;
	extern UWCOMBAT_API FNativeGameplayTag Ability_Defensive;

	// ========== Status Effects ==========
	extern UWCOMBAT_API FNativeGameplayTag Status_Stunned;
	extern UWCOMBAT_API FNativeGameplayTag Status_Slowed;
	extern UWCOMBAT_API FNativeGameplayTag Status_Rooted;
	extern UWCOMBAT_API FNativeGameplayTag Status_Silenced;
	extern UWCOMBAT_API FNativeGameplayTag Status_Blinded;
	extern UWCOMBAT_API FNativeGameplayTag Status_Poisoned;
	extern UWCOMBAT_API FNativeGameplayTag Status_Burning;
	extern UWCOMBAT_API FNativeGameplayTag Status_Frozen;
	extern UWCOMBAT_API FNativeGameplayTag Status_Bleeding;
	extern UWCOMBAT_API FNativeGameplayTag Status_Confused;
	extern UWCOMBAT_API FNativeGameplayTag Status_Feared;
	extern UWCOMBAT_API FNativeGameplayTag Status_Invisible;
	extern UWCOMBAT_API FNativeGameplayTag Status_Invulnerable;
	extern UWCOMBAT_API FNativeGameplayTag Status_Shielded;
	extern UWCOMBAT_API FNativeGameplayTag Status_Hasted;
	extern UWCOMBAT_API FNativeGameplayTag Status_Empowered;
	extern UWCOMBAT_API FNativeGameplayTag Status_Weakened;
	extern UWCOMBAT_API FNativeGameplayTag Status_Regenerating;
	extern UWCOMBAT_API FNativeGameplayTag Status_Enraged;

	// ========== Effect Types ==========
	extern UWCOMBAT_API FNativeGameplayTag Effect_Buff;
	extern UWCOMBAT_API FNativeGameplayTag Effect_Debuff;
	extern UWCOMBAT_API FNativeGameplayTag Effect_DoT;
	extern UWCOMBAT_API FNativeGameplayTag Effect_HoT;
	extern UWCOMBAT_API FNativeGameplayTag Effect_Instant;
	extern UWCOMBAT_API FNativeGameplayTag Effect_Duration;
	extern UWCOMBAT_API FNativeGameplayTag Effect_Aura;
	extern UWCOMBAT_API FNativeGameplayTag Effect_Stack;

	// ========== Combat State ==========
	extern UWCOMBAT_API FNativeGameplayTag Combat_InCombat;
	extern UWCOMBAT_API FNativeGameplayTag Combat_OutOfCombat;
	extern UWCOMBAT_API FNativeGameplayTag Combat_Blocking;
	extern UWCOMBAT_API FNativeGameplayTag Combat_Dodging;
	extern UWCOMBAT_API FNativeGameplayTag Combat_Parrying;
	extern UWCOMBAT_API FNativeGameplayTag Combat_Casting;
	extern UWCOMBAT_API FNativeGameplayTag Combat_Channeling;
	extern UWCOMBAT_API FNativeGameplayTag Combat_Aiming;

	// ========== Cooldown Tags ==========
	extern UWCOMBAT_API FNativeGameplayTag Cooldown_Ability;
	extern UWCOMBAT_API FNativeGameplayTag Cooldown_Dodge;
	extern UWCOMBAT_API FNativeGameplayTag Cooldown_Block;
	extern UWCOMBAT_API FNativeGameplayTag Cooldown_Ultimate;
}
