// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * BTPP gameplay tag declarations.
 *
 * Mirrors EUWBTNodeStatus on the tag side and exposes lifecycle events
 * for any subsystem wanting to subscribe via FGameplayMessageRouter.
 *
 * Defined in UWBTPPTags.cpp.
 */
namespace UWTags
{
	// Status mirror — handy for UMG bindings / GameplayCues.
	extern UWAI_API FNativeGameplayTag BTPP_Status_Running;
	extern UWAI_API FNativeGameplayTag BTPP_Status_Success;
	extern UWAI_API FNativeGameplayTag BTPP_Status_Failure;

	// Tree / node lifecycle broadcasts.
	extern UWAI_API FNativeGameplayTag BTPP_Event_NodeStarted;
	extern UWAI_API FNativeGameplayTag BTPP_Event_NodeCompleted;
	extern UWAI_API FNativeGameplayTag BTPP_Event_TreeRestarted;
}
