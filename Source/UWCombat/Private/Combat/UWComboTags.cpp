// Copyright NALWorlds Team. All Rights Reserved.

#include "Combat/UWComboTags.h"

namespace UWTags
{
	// Combo Input
	UE_DEFINE_GAMEPLAY_TAG(Combo_LightAttack, "UW.Combo.LightAttack");
	UE_DEFINE_GAMEPLAY_TAG(Combo_HeavyAttack, "UW.Combo.HeavyAttack");
	UE_DEFINE_GAMEPLAY_TAG(Combo_SpecialAttack, "UW.Combo.SpecialAttack");
	UE_DEFINE_GAMEPLAY_TAG(Combo_LaunchAttack, "UW.Combo.LaunchAttack");
	UE_DEFINE_GAMEPLAY_TAG(Combo_SlamAttack, "UW.Combo.SlamAttack");

	// Combo State
	UE_DEFINE_GAMEPLAY_TAG(ComboState_Idle, "UW.ComboState.Idle");
	UE_DEFINE_GAMEPLAY_TAG(ComboState_Active, "UW.ComboState.Active");
	UE_DEFINE_GAMEPLAY_TAG(ComboState_Window, "UW.ComboState.Window");
	UE_DEFINE_GAMEPLAY_TAG(ComboState_Recovery, "UW.ComboState.Recovery");
	UE_DEFINE_GAMEPLAY_TAG(ComboState_Finisher, "UW.ComboState.Finisher");

	// Combo Category
	UE_DEFINE_GAMEPLAY_TAG(ComboCategory_Sword, "UW.ComboCategory.Sword");
	UE_DEFINE_GAMEPLAY_TAG(ComboCategory_Fist, "UW.ComboCategory.Fist");
	UE_DEFINE_GAMEPLAY_TAG(ComboCategory_Staff, "UW.ComboCategory.Staff");
	UE_DEFINE_GAMEPLAY_TAG(ComboCategory_Dual, "UW.ComboCategory.Dual");
	UE_DEFINE_GAMEPLAY_TAG(ComboCategory_GreatWeapon, "UW.ComboCategory.GreatWeapon");
	UE_DEFINE_GAMEPLAY_TAG(ComboCategory_Spear, "UW.ComboCategory.Spear");
}
