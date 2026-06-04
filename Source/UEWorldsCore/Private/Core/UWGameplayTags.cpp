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
    UE_DEFINE_GAMEPLAY_TAG(Score_Suicide, "UW.Score.Suicide");
    UE_DEFINE_GAMEPLAY_TAG(Score_Teamkill, "UW.Score.Teamkill");
    UE_DEFINE_GAMEPLAY_TAG(Score_Headshot, "UW.Score.Headshot");
    UE_DEFINE_GAMEPLAY_TAG(Score_MultiKill, "UW.Score.MultiKill");
    UE_DEFINE_GAMEPLAY_TAG(Score_KillStreak, "UW.Score.KillStreak");
    UE_DEFINE_GAMEPLAY_TAG(Score_FirstBlood, "UW.Score.FirstBlood");
    UE_DEFINE_GAMEPLAY_TAG(Score_ObjectiveCapture, "UW.Score.ObjectiveCapture");
    UE_DEFINE_GAMEPLAY_TAG(Score_ObjectiveDefend, "UW.Score.ObjectiveDefend");
    UE_DEFINE_GAMEPLAY_TAG(Score_FlagCapture, "UW.Score.FlagCapture");
    UE_DEFINE_GAMEPLAY_TAG(Score_FlagReturn, "UW.Score.FlagReturn");
    UE_DEFINE_GAMEPLAY_TAG(Score_Objective, "UW.Score.Objective");
    UE_DEFINE_GAMEPLAY_TAG(Score_Custom, "UW.Score.Custom");

    UE_DEFINE_GAMEPLAY_TAG(Context_Kill_Headshot, "UW.Context.Kill.Headshot");
    UE_DEFINE_GAMEPLAY_TAG(Context_Kill_Teamkill, "UW.Context.Kill.Teamkill");
    UE_DEFINE_GAMEPLAY_TAG(Context_Kill_FirstBlood, "UW.Context.Kill.FirstBlood");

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
    UE_DEFINE_GAMEPLAY_TAG(Damage_Electric, "UW.Damage.Electric");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Ice, "UW.Damage.Ice");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Acid, "UW.Damage.Acid");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Void, "UW.Damage.Void");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Environment, "UW.Damage.Environment");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Overflow, "UW.Damage.Overflow");

    UE_DEFINE_GAMEPLAY_TAG(Modifier_Op_Additive, "UW.Modifier.Op.Additive");
    UE_DEFINE_GAMEPLAY_TAG(Modifier_Op_Multiplicative, "UW.Modifier.Op.Multiplicative");
    UE_DEFINE_GAMEPLAY_TAG(Modifier_Op_Override, "UW.Modifier.Op.Override");

    UE_DEFINE_GAMEPLAY_TAG(Team_None, "UW.Team.None");
    UE_DEFINE_GAMEPLAY_TAG(Team_Spectator, "UW.Team.Spectator");

    UE_DEFINE_GAMEPLAY_TAG(SpatialRegionRoom,        "UW.Spatial.Region.Room");
    UE_DEFINE_GAMEPLAY_TAG(SpatialRegionOutdoor,     "UW.Spatial.Region.Outdoor");

    UE_DEFINE_GAMEPLAY_TAG(NavigationCover,          "UW.Navigation.Cover");
    UE_DEFINE_GAMEPLAY_TAG(NavigationVantage,        "UW.Navigation.Vantage");
    UE_DEFINE_GAMEPLAY_TAG(NavigationChoke,          "UW.Navigation.Choke");
    UE_DEFINE_GAMEPLAY_TAG(NavigationDeadEnd,        "UW.Navigation.DeadEnd");
    UE_DEFINE_GAMEPLAY_TAG(NavigationLoop,           "UW.Navigation.Loop");

    UE_DEFINE_GAMEPLAY_TAG(LightingBright,           "UW.Lighting.Bright");
    UE_DEFINE_GAMEPLAY_TAG(LightingDark,             "UW.Lighting.Dark");
    UE_DEFINE_GAMEPLAY_TAG(LightingSwitchable,       "UW.Lighting.Switchable");

    UE_DEFINE_GAMEPLAY_TAG(EnvironmentReverbSmall,   "UW.Environment.Reverb.Small");
    UE_DEFINE_GAMEPLAY_TAG(EnvironmentReverbMedium,  "UW.Environment.Reverb.Medium");
    UE_DEFINE_GAMEPLAY_TAG(EnvironmentReverbLarge,   "UW.Environment.Reverb.Large");
}
