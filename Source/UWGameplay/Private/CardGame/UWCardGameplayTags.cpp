// Copyright NALWorlds Team. All Rights Reserved.

#include "CardGame/UWCardGameplayTags.h"

namespace UWTags
{
    UE_DEFINE_GAMEPLAY_TAG(Card_Type_Spell, "UW.Card.Type.Spell");
    UE_DEFINE_GAMEPLAY_TAG(Card_Type_Creature, "UW.Card.Type.Creature");
    UE_DEFINE_GAMEPLAY_TAG(Card_Type_Equipment, "UW.Card.Type.Equipment");
    UE_DEFINE_GAMEPLAY_TAG(Card_Type_Artifact, "UW.Card.Type.Artifact");

    UE_DEFINE_GAMEPLAY_TAG(Card_Element_Fire, "UW.Card.Element.Fire");
    UE_DEFINE_GAMEPLAY_TAG(Card_Element_Water, "UW.Card.Element.Water");
    UE_DEFINE_GAMEPLAY_TAG(Card_Element_Earth, "UW.Card.Element.Earth");
    UE_DEFINE_GAMEPLAY_TAG(Card_Element_Air, "UW.Card.Element.Air");
    UE_DEFINE_GAMEPLAY_TAG(Card_Element_Void, "UW.Card.Element.Void");

    UE_DEFINE_GAMEPLAY_TAG(Card_Event_Drawn, "UW.Card.Event.Drawn");
    UE_DEFINE_GAMEPLAY_TAG(Card_Event_Played, "UW.Card.Event.Played");
    UE_DEFINE_GAMEPLAY_TAG(Card_Event_Discarded, "UW.Card.Event.Discarded");
    UE_DEFINE_GAMEPLAY_TAG(Card_Event_Exiled, "UW.Card.Event.Exiled");

    UE_DEFINE_GAMEPLAY_TAG(Card_Phase_Untap, "UW.Card.Phase.Untap");
    UE_DEFINE_GAMEPLAY_TAG(Card_Phase_Upkeep, "UW.Card.Phase.Upkeep");
    UE_DEFINE_GAMEPLAY_TAG(Card_Phase_Draw, "UW.Card.Phase.Draw");
    UE_DEFINE_GAMEPLAY_TAG(Card_Phase_Main, "UW.Card.Phase.Main");
    UE_DEFINE_GAMEPLAY_TAG(Card_Phase_Combat, "UW.Card.Phase.Combat");
    UE_DEFINE_GAMEPLAY_TAG(Card_Phase_End, "UW.Card.Phase.End");
}
