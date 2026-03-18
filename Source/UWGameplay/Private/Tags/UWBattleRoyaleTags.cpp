// Copyright NALWorlds Team. All Rights Reserved.

#include "Tags/UWBattleRoyaleTags.h"

namespace UWTags
{
	// BR Mode
	UE_DEFINE_GAMEPLAY_TAG(Mode_BattleRoyale, "UW.Mode.BattleRoyale");

	// BR Phase
	UE_DEFINE_GAMEPLAY_TAG(BR_Warmup, "UW.BR.Warmup");
	UE_DEFINE_GAMEPLAY_TAG(BR_Drop, "UW.BR.Drop");
	UE_DEFINE_GAMEPLAY_TAG(BR_Playing, "UW.BR.Playing");
	UE_DEFINE_GAMEPLAY_TAG(BR_Final, "UW.BR.Final");
	UE_DEFINE_GAMEPLAY_TAG(BR_GameOver, "UW.BR.GameOver");

	// Loot Tiers
	UE_DEFINE_GAMEPLAY_TAG(LootTier_Common, "UW.LootTier.Common");
	UE_DEFINE_GAMEPLAY_TAG(LootTier_Uncommon, "UW.LootTier.Uncommon");
	UE_DEFINE_GAMEPLAY_TAG(LootTier_Rare, "UW.LootTier.Rare");
	UE_DEFINE_GAMEPLAY_TAG(LootTier_Epic, "UW.LootTier.Epic");
	UE_DEFINE_GAMEPLAY_TAG(LootTier_Legendary, "UW.LootTier.Legendary");

	// BR Events
	UE_DEFINE_GAMEPLAY_TAG(BREvent_ZoneShrink, "UW.BREvent.ZoneShrink");
	UE_DEFINE_GAMEPLAY_TAG(BREvent_AirDrop, "UW.BREvent.AirDrop");
	UE_DEFINE_GAMEPLAY_TAG(BREvent_FinalCircle, "UW.BREvent.FinalCircle");
}
