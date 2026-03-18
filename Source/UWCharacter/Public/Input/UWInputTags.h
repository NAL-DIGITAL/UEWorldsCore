// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

/**
 * Input gameplay tags for UW.
 *
 * Two categories:
 *   UW.Input.*    — Action tags (Move, Look, Jump, etc.)
 *   UW.Platform.* — Platform/device trait tags for IMC filtering
 */
namespace UWTags
{
	// ========== Input Actions ==========

	/** Movement (Axis2D — WASD / Left Stick) */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Move);

	/** Mouse look (Axis2D — mouse delta) */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Look_Mouse);

	/** Gamepad/stick look (Axis2D — right stick, needs sensitivity scaling) */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Look_Stick);

	/** Touch look (Axis2D — touch drag) */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Look_Touch);

	/** Jump */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Jump);

	/** Sprint (hold) */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Sprint);

	/** Crouch (toggle or hold) */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Crouch);

	/** Interact with focused object */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Interact);

	/** Primary attack / fire */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Attack);

	/** Secondary attack / ADS / alt fire */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_AltAttack);

	/** Reload weapon */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Reload);

	/** Open/close inventory */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Inventory);

	/** Open/close menu (pause/escape) */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Menu);

	/** Open chat */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Chat);

	/** Emote wheel */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Emote);

	/** Auto-run toggle */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_AutoRun);

	/** Camera mode toggle (1st/3rd person) */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Camera_Toggle);

	/** Photo mode */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Camera_Photo);

	/** Scoreboard (hold to show) */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Scoreboard);

	/** Use equipped item */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_UseItem);

	/** Drop item */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_DropItem);

	/** Quick slot 1-4 */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_QuickSlot1);
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_QuickSlot2);
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_QuickSlot3);
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_QuickSlot4);

	// ========== VR-Specific Actions ==========

	/** VR grip (grab objects) */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_VR_Grip);

	/** VR teleport (locomotion) */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_VR_Teleport);

	/** VR snap turn */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_VR_SnapTurn);

	// ========== Platform / Input Device Traits ==========

	/** Keyboard + Mouse input device */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Platform_Input_KeyboardMouse);

	/** Gamepad input device (any controller) */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Platform_Input_Gamepad);

	/** Touchscreen input */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Platform_Input_Touch);

	/** VR controller input */
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Platform_Input_VR);

	// Console sub-types (for icon display, not IMC selection)
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Platform_Console_Xbox);
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Platform_Console_PlayStation);
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Platform_Console_Switch);

	// Mobile sub-types
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Platform_Mobile_iOS);
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Platform_Mobile_Android);

	// VR sub-types
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Platform_VR_Quest);
	UWCHARACTER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Platform_VR_PCVR);
}
