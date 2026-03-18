// Copyright NALWorlds Team. All Rights Reserved.

#include "Combat/UWAbilityTags.h"

namespace UWTags
{
	// Ability Categories
	UE_DEFINE_GAMEPLAY_TAG(Ability_Melee, "UW.Ability.Melee");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Ranged, "UW.Ability.Ranged");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Magic, "UW.Ability.Magic");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Support, "UW.Ability.Support");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Ultimate, "UW.Ability.Ultimate");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Passive, "UW.Ability.Passive");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Movement, "UW.Ability.Movement");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Utility, "UW.Ability.Utility");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Defensive, "UW.Ability.Defensive");

	// Status Effects
	UE_DEFINE_GAMEPLAY_TAG(Status_Stunned, "UW.Status.Stunned");
	UE_DEFINE_GAMEPLAY_TAG(Status_Slowed, "UW.Status.Slowed");
	UE_DEFINE_GAMEPLAY_TAG(Status_Rooted, "UW.Status.Rooted");
	UE_DEFINE_GAMEPLAY_TAG(Status_Silenced, "UW.Status.Silenced");
	UE_DEFINE_GAMEPLAY_TAG(Status_Blinded, "UW.Status.Blinded");
	UE_DEFINE_GAMEPLAY_TAG(Status_Poisoned, "UW.Status.Poisoned");
	UE_DEFINE_GAMEPLAY_TAG(Status_Burning, "UW.Status.Burning");
	UE_DEFINE_GAMEPLAY_TAG(Status_Frozen, "UW.Status.Frozen");
	UE_DEFINE_GAMEPLAY_TAG(Status_Bleeding, "UW.Status.Bleeding");
	UE_DEFINE_GAMEPLAY_TAG(Status_Confused, "UW.Status.Confused");
	UE_DEFINE_GAMEPLAY_TAG(Status_Feared, "UW.Status.Feared");
	UE_DEFINE_GAMEPLAY_TAG(Status_Invisible, "UW.Status.Invisible");
	UE_DEFINE_GAMEPLAY_TAG(Status_Invulnerable, "UW.Status.Invulnerable");
	UE_DEFINE_GAMEPLAY_TAG(Status_Shielded, "UW.Status.Shielded");
	UE_DEFINE_GAMEPLAY_TAG(Status_Hasted, "UW.Status.Hasted");
	UE_DEFINE_GAMEPLAY_TAG(Status_Empowered, "UW.Status.Empowered");
	UE_DEFINE_GAMEPLAY_TAG(Status_Weakened, "UW.Status.Weakened");
	UE_DEFINE_GAMEPLAY_TAG(Status_Regenerating, "UW.Status.Regenerating");
	UE_DEFINE_GAMEPLAY_TAG(Status_Enraged, "UW.Status.Enraged");

	// Effect Types
	UE_DEFINE_GAMEPLAY_TAG(Effect_Buff, "UW.Effect.Buff");
	UE_DEFINE_GAMEPLAY_TAG(Effect_Debuff, "UW.Effect.Debuff");
	UE_DEFINE_GAMEPLAY_TAG(Effect_DoT, "UW.Effect.DoT");
	UE_DEFINE_GAMEPLAY_TAG(Effect_HoT, "UW.Effect.HoT");
	UE_DEFINE_GAMEPLAY_TAG(Effect_Instant, "UW.Effect.Instant");
	UE_DEFINE_GAMEPLAY_TAG(Effect_Duration, "UW.Effect.Duration");
	UE_DEFINE_GAMEPLAY_TAG(Effect_Aura, "UW.Effect.Aura");
	UE_DEFINE_GAMEPLAY_TAG(Effect_Stack, "UW.Effect.Stack");

	// Combat State
	UE_DEFINE_GAMEPLAY_TAG(Combat_InCombat, "UW.Combat.InCombat");
	UE_DEFINE_GAMEPLAY_TAG(Combat_OutOfCombat, "UW.Combat.OutOfCombat");
	UE_DEFINE_GAMEPLAY_TAG(Combat_Blocking, "UW.Combat.Blocking");
	UE_DEFINE_GAMEPLAY_TAG(Combat_Dodging, "UW.Combat.Dodging");
	UE_DEFINE_GAMEPLAY_TAG(Combat_Parrying, "UW.Combat.Parrying");
	UE_DEFINE_GAMEPLAY_TAG(Combat_Casting, "UW.Combat.Casting");
	UE_DEFINE_GAMEPLAY_TAG(Combat_Channeling, "UW.Combat.Channeling");
	UE_DEFINE_GAMEPLAY_TAG(Combat_Aiming, "UW.Combat.Aiming");

	// Cooldown Tags
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Ability, "UW.Cooldown.Ability");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Dodge, "UW.Cooldown.Dodge");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Block, "UW.Cooldown.Block");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Ultimate, "UW.Cooldown.Ultimate");
}
