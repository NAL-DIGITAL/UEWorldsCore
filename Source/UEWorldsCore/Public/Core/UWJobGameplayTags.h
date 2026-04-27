// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWJobGameplayTags — Tags for the Job/Career subsystem.
 * Used by UWJobSubsystem, AUWJobBoard, and message-bus listeners
 * to react to shift state, applications, and promotions.
 */
namespace UWTags
{
	// ========== Job Events ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Job_Event_BoardOpened;
	extern UEWORLDSCORE_API FNativeGameplayTag Job_Event_ShiftStarted;
	extern UEWORLDSCORE_API FNativeGameplayTag Job_Event_ShiftComplete;
	extern UEWORLDSCORE_API FNativeGameplayTag Job_Event_Promoted;

	// ========== Job Actions ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Job_Action_Accept;
	extern UEWORLDSCORE_API FNativeGameplayTag Job_Action_Quit;
	extern UEWORLDSCORE_API FNativeGameplayTag Job_Action_Switch;

	// ========== Job Stats ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Job_Stat_HoursWorked;
	extern UEWORLDSCORE_API FNativeGameplayTag Job_Stat_TotalEarnings;
}
