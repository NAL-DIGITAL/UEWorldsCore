// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWGameplayTags.h"

namespace UWTags
{
    UE_DEFINE_GAMEPLAY_TAG(State_Character_Alive, "UW.State.Character.Alive");
    UE_DEFINE_GAMEPLAY_TAG(State_Character_Dying, "UW.State.Character.Dying");
    UE_DEFINE_GAMEPLAY_TAG(State_Character_Dead, "UW.State.Character.Dead");
    UE_DEFINE_GAMEPLAY_TAG(State_Character_Respawning, "UW.State.Character.Respawning");

    UE_DEFINE_GAMEPLAY_TAG(State_Primitive_Inactive, "UW.State.Primitive.Inactive");
    UE_DEFINE_GAMEPLAY_TAG(State_Primitive_Active, "UW.State.Primitive.Active");
    UE_DEFINE_GAMEPLAY_TAG(State_Primitive_Disabled, "UW.State.Primitive.Disabled");

    UE_DEFINE_GAMEPLAY_TAG(Score_Kill, "UW.Score.Kill");
    UE_DEFINE_GAMEPLAY_TAG(Score_Assist, "UW.Score.Assist");
    UE_DEFINE_GAMEPLAY_TAG(Score_Death, "UW.Score.Death");
    UE_DEFINE_GAMEPLAY_TAG(Score_Objective, "UW.Score.Objective");
    UE_DEFINE_GAMEPLAY_TAG(Score_Custom, "UW.Score.Custom");

    UE_DEFINE_GAMEPLAY_TAG(Slot_MainHand, "UW.Slot.MainHand");
    UE_DEFINE_GAMEPLAY_TAG(Slot_OffHand, "UW.Slot.OffHand");
    UE_DEFINE_GAMEPLAY_TAG(Slot_TwoHanded, "UW.Slot.TwoHanded");
    UE_DEFINE_GAMEPLAY_TAG(Slot_Head, "UW.Slot.Head");
    UE_DEFINE_GAMEPLAY_TAG(Slot_Chest, "UW.Slot.Chest");
    UE_DEFINE_GAMEPLAY_TAG(Slot_Hands, "UW.Slot.Hands");
    UE_DEFINE_GAMEPLAY_TAG(Slot_Legs, "UW.Slot.Legs");
    UE_DEFINE_GAMEPLAY_TAG(Slot_Feet, "UW.Slot.Feet");
    UE_DEFINE_GAMEPLAY_TAG(Slot_Accessory1, "UW.Slot.Accessory1");
    UE_DEFINE_GAMEPLAY_TAG(Slot_Accessory2, "UW.Slot.Accessory2");
    UE_DEFINE_GAMEPLAY_TAG(Slot_Back, "UW.Slot.Back");

    UE_DEFINE_GAMEPLAY_TAG(Damage_Physical, "UW.Damage.Physical");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Fire, "UW.Damage.Fire");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Poison, "UW.Damage.Poison");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Fall, "UW.Damage.Fall");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Environment, "UW.Damage.Environment");

    UE_DEFINE_GAMEPLAY_TAG(Modifier_Op_Additive, "UW.Modifier.Op.Additive");
    UE_DEFINE_GAMEPLAY_TAG(Modifier_Op_Multiplicative, "UW.Modifier.Op.Multiplicative");
    UE_DEFINE_GAMEPLAY_TAG(Modifier_Op_Override, "UW.Modifier.Op.Override");

    UE_DEFINE_GAMEPLAY_TAG(Team_None, "UW.Team.None");
    UE_DEFINE_GAMEPLAY_TAG(Team_Spectator, "UW.Team.Spectator");
}
