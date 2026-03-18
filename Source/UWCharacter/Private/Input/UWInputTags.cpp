// Copyright NALWorlds Team. All Rights Reserved.

#include "Input/UWInputTags.h"

namespace UWTags
{
	// ========== Input Actions ==========
	UE_DEFINE_GAMEPLAY_TAG(Input_Move,           "UW.Input.Move");
	UE_DEFINE_GAMEPLAY_TAG(Input_Look_Mouse,     "UW.Input.Look.Mouse");
	UE_DEFINE_GAMEPLAY_TAG(Input_Look_Stick,     "UW.Input.Look.Stick");
	UE_DEFINE_GAMEPLAY_TAG(Input_Look_Touch,     "UW.Input.Look.Touch");
	UE_DEFINE_GAMEPLAY_TAG(Input_Jump,           "UW.Input.Jump");
	UE_DEFINE_GAMEPLAY_TAG(Input_Sprint,         "UW.Input.Sprint");
	UE_DEFINE_GAMEPLAY_TAG(Input_Crouch,         "UW.Input.Crouch");
	UE_DEFINE_GAMEPLAY_TAG(Input_Interact,       "UW.Input.Interact");
	UE_DEFINE_GAMEPLAY_TAG(Input_Attack,         "UW.Input.Attack");
	UE_DEFINE_GAMEPLAY_TAG(Input_AltAttack,      "UW.Input.AltAttack");
	UE_DEFINE_GAMEPLAY_TAG(Input_Reload,         "UW.Input.Reload");
	UE_DEFINE_GAMEPLAY_TAG(Input_Inventory,      "UW.Input.Inventory");
	UE_DEFINE_GAMEPLAY_TAG(Input_Menu,           "UW.Input.Menu");
	UE_DEFINE_GAMEPLAY_TAG(Input_Chat,           "UW.Input.Chat");
	UE_DEFINE_GAMEPLAY_TAG(Input_Emote,          "UW.Input.Emote");
	UE_DEFINE_GAMEPLAY_TAG(Input_AutoRun,        "UW.Input.AutoRun");
	UE_DEFINE_GAMEPLAY_TAG(Input_Camera_Toggle,  "UW.Input.Camera.Toggle");
	UE_DEFINE_GAMEPLAY_TAG(Input_Camera_Photo,   "UW.Input.Camera.Photo");
	UE_DEFINE_GAMEPLAY_TAG(Input_Scoreboard,     "UW.Input.Scoreboard");
	UE_DEFINE_GAMEPLAY_TAG(Input_UseItem,        "UW.Input.UseItem");
	UE_DEFINE_GAMEPLAY_TAG(Input_DropItem,       "UW.Input.DropItem");
	UE_DEFINE_GAMEPLAY_TAG(Input_QuickSlot1,     "UW.Input.QuickSlot.1");
	UE_DEFINE_GAMEPLAY_TAG(Input_QuickSlot2,     "UW.Input.QuickSlot.2");
	UE_DEFINE_GAMEPLAY_TAG(Input_QuickSlot3,     "UW.Input.QuickSlot.3");
	UE_DEFINE_GAMEPLAY_TAG(Input_QuickSlot4,     "UW.Input.QuickSlot.4");

	// ========== VR-Specific Actions ==========
	UE_DEFINE_GAMEPLAY_TAG(Input_VR_Grip,        "UW.Input.VR.Grip");
	UE_DEFINE_GAMEPLAY_TAG(Input_VR_Teleport,    "UW.Input.VR.Teleport");
	UE_DEFINE_GAMEPLAY_TAG(Input_VR_SnapTurn,    "UW.Input.VR.SnapTurn");

	// ========== Platform / Input Device Traits ==========
	UE_DEFINE_GAMEPLAY_TAG(Platform_Input_KeyboardMouse,  "UW.Platform.Input.KeyboardMouse");
	UE_DEFINE_GAMEPLAY_TAG(Platform_Input_Gamepad,        "UW.Platform.Input.Gamepad");
	UE_DEFINE_GAMEPLAY_TAG(Platform_Input_Touch,          "UW.Platform.Input.Touch");
	UE_DEFINE_GAMEPLAY_TAG(Platform_Input_VR,             "UW.Platform.Input.VR");

	UE_DEFINE_GAMEPLAY_TAG(Platform_Console_Xbox,         "UW.Platform.Console.Xbox");
	UE_DEFINE_GAMEPLAY_TAG(Platform_Console_PlayStation,   "UW.Platform.Console.PlayStation");
	UE_DEFINE_GAMEPLAY_TAG(Platform_Console_Switch,        "UW.Platform.Console.Switch");

	UE_DEFINE_GAMEPLAY_TAG(Platform_Mobile_iOS,            "UW.Platform.Mobile.iOS");
	UE_DEFINE_GAMEPLAY_TAG(Platform_Mobile_Android,        "UW.Platform.Mobile.Android");

	UE_DEFINE_GAMEPLAY_TAG(Platform_VR_Quest,              "UW.Platform.VR.Quest");
	UE_DEFINE_GAMEPLAY_TAG(Platform_VR_PCVR,               "UW.Platform.VR.PCVR");
}
