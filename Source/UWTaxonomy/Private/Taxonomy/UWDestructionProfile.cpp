// Copyright NALWorlds Team. All Rights Reserved.

#include "Taxonomy/UWDestructionProfile.h"
#include "Taxonomy/UWTaxonomyTags.h"

FUWDestructionProfile UUWDestructionProfileLibrary::GetDefaultDestructionProfile(const FGameplayTag& MaterialTag)
{
	FUWDestructionProfile Profile;

	// --- Worked examples (the pattern to follow) ---

	// Glass: shatters instantly into shards, breaks on touch, purely cosmetic.
	if (MaterialTag == UWTags::Taxonomy_Material_Glass.GetTag())
	{
		Profile.Pattern   = UWTags::Taxonomy_Function_Destructible_Shatter.GetTag();
		Profile.Integrity = UWTags::Taxonomy_Destruction_Integrity_Fragile.GetTag();
		Profile.NetTier   = UWTags::Taxonomy_Destruction_Net_Cosmetic.GetTag();
		return Profile;
	}

	// Wood: splinters into planks, weak (hand weapons), cosmetic by default.
	if (MaterialTag == UWTags::Taxonomy_Material_Wood.GetTag())
	{
		Profile.Pattern   = UWTags::Taxonomy_Function_Destructible_Splinter.GetTag();
		Profile.Integrity = UWTags::Taxonomy_Destruction_Integrity_Light.GetTag();
		Profile.NetTier   = UWTags::Taxonomy_Destruction_Net_Cosmetic.GetTag();
		return Profile;
	}

	// Stone/concrete: crumbles into rubble + dust, tough, cosmetic.
	if (MaterialTag == UWTags::Taxonomy_Material_Stone.GetTag())
	{
		Profile.Pattern   = UWTags::Taxonomy_Function_Destructible_Crumble.GetTag();
		Profile.Integrity = UWTags::Taxonomy_Destruction_Integrity_Reinforced.GetTag();
		Profile.NetTier   = UWTags::Taxonomy_Destruction_Net_Cosmetic.GetTag();
		return Profile;
	}

	// Metal: deforms/dents rather than fully vanishing, tough, cosmetic.
	if (MaterialTag == UWTags::Taxonomy_Material_Metal.GetTag())
	{
		Profile.Pattern   = UWTags::Taxonomy_Function_Destructible_Dent.GetTag();
		Profile.Integrity = UWTags::Taxonomy_Destruction_Integrity_Reinforced.GetTag();
		Profile.NetTier   = UWTags::Taxonomy_Destruction_Net_Cosmetic.GetTag();
		return Profile;
	}

	// Crystal: shatters like glass but tougher shards, fragile, cosmetic.
	if (MaterialTag == UWTags::Taxonomy_Material_Crystal.GetTag())
	{
		Profile.Pattern   = UWTags::Taxonomy_Function_Destructible_Shatter.GetTag();
		Profile.Integrity = UWTags::Taxonomy_Destruction_Integrity_Fragile.GetTag();
		Profile.NetTier   = UWTags::Taxonomy_Destruction_Net_Cosmetic.GetTag();
		return Profile;
	}

	// Ice: shatters, a touch tougher than glass, cosmetic.
	if (MaterialTag == UWTags::Taxonomy_Material_Ice.GetTag())
	{
		Profile.Pattern   = UWTags::Taxonomy_Function_Destructible_Shatter.GetTag();
		Profile.Integrity = UWTags::Taxonomy_Destruction_Integrity_Light.GetTag();
		Profile.NetTier   = UWTags::Taxonomy_Destruction_Net_Cosmetic.GetTag();
		return Profile;
	}

	// Bone: cracks/splinters like wood, light, cosmetic.
	if (MaterialTag == UWTags::Taxonomy_Material_Bone.GetTag())
	{
		Profile.Pattern   = UWTags::Taxonomy_Function_Destructible_Splinter.GetTag();
		Profile.Integrity = UWTags::Taxonomy_Destruction_Integrity_Light.GetTag();
		Profile.NetTier   = UWTags::Taxonomy_Destruction_Net_Cosmetic.GetTag();
		return Profile;
	}

	// Fabric: doesn't "break" — tears / swaps to a damaged state, fragile, cosmetic.
	if (MaterialTag == UWTags::Taxonomy_Material_Fabric.GetTag())
	{
		Profile.Pattern   = UWTags::Taxonomy_Function_Destructible_StateSwap.GetTag();
		Profile.Integrity = UWTags::Taxonomy_Destruction_Integrity_Fragile.GetTag();
		Profile.NetTier   = UWTags::Taxonomy_Destruction_Net_Cosmetic.GetTag();
		return Profile;
	}

	// Fallback for any unmapped / unknown material: the safe networked default.
	// State-swap is cheap, deterministic, and replication-friendly — never wrong.
	Profile.Pattern   = UWTags::Taxonomy_Function_Destructible_StateSwap.GetTag();
	Profile.Integrity = UWTags::Taxonomy_Destruction_Integrity_Standard.GetTag();
	Profile.NetTier   = UWTags::Taxonomy_Destruction_Net_Cosmetic.GetTag();
	return Profile;
}
