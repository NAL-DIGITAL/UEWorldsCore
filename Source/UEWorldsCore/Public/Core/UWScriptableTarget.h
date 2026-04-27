// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "UWScriptableTarget.generated.h"

/**
 * Marker interface — implemented by classes that are intentionally exposed
 * to the scripting layer (Lua, HTTP API) for property writes.
 *
 * Replaces the old class-name "UW" prefix sniffing in FUWPropertySecurity:
 * the prefix check could be bypassed by any third-party plugin naming a
 * class "UWAttacker", whereas this interface is an explicit opt-in by
 * the engineer who owns the class.
 *
 * No methods — purely a tag/marker. AUWPrimitive and AUWCharacter
 * implement this; everything else is denied by default.
 */
UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UUWScriptableTarget : public UInterface
{
	GENERATED_BODY()
};

class UEWORLDSCORE_API IUWScriptableTarget
{
	GENERATED_BODY()
};
