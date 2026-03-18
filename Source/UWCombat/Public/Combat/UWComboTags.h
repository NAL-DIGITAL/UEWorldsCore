// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWComboTags -- Gameplay tags for the combo system.
 * Covers combo input types, combo state tracking, and weapon category classification.
 */
namespace UWTags
{
	// ========== Combo Input ==========
	extern UWCOMBAT_API FNativeGameplayTag Combo_LightAttack;
	extern UWCOMBAT_API FNativeGameplayTag Combo_HeavyAttack;
	extern UWCOMBAT_API FNativeGameplayTag Combo_SpecialAttack;
	extern UWCOMBAT_API FNativeGameplayTag Combo_LaunchAttack;
	extern UWCOMBAT_API FNativeGameplayTag Combo_SlamAttack;

	// ========== Combo State ==========
	extern UWCOMBAT_API FNativeGameplayTag ComboState_Idle;
	extern UWCOMBAT_API FNativeGameplayTag ComboState_Active;
	extern UWCOMBAT_API FNativeGameplayTag ComboState_Window;
	extern UWCOMBAT_API FNativeGameplayTag ComboState_Recovery;
	extern UWCOMBAT_API FNativeGameplayTag ComboState_Finisher;

	// ========== Combo Category ==========
	extern UWCOMBAT_API FNativeGameplayTag ComboCategory_Sword;
	extern UWCOMBAT_API FNativeGameplayTag ComboCategory_Fist;
	extern UWCOMBAT_API FNativeGameplayTag ComboCategory_Staff;
	extern UWCOMBAT_API FNativeGameplayTag ComboCategory_Dual;
	extern UWCOMBAT_API FNativeGameplayTag ComboCategory_GreatWeapon;
	extern UWCOMBAT_API FNativeGameplayTag ComboCategory_Spear;
}
