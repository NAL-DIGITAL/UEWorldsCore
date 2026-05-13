// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWTechTreeTags — Native tags describing the per-node status of any tech tree.
 * Mirrors EUWTechNodeStatus so designers can tag UI widgets / FX without
 * hard-referencing the enum.
 */
namespace UWTags
{
	// ========== Tech Tree Status ==========
	extern UWPROGRESSION_API FNativeGameplayTag Tech_Status_Locked;
	extern UWPROGRESSION_API FNativeGameplayTag Tech_Status_Available;
	extern UWPROGRESSION_API FNativeGameplayTag Tech_Status_InProgress;
	extern UWPROGRESSION_API FNativeGameplayTag Tech_Status_Researched;
}
