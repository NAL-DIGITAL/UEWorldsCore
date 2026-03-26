// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/UnrealType.h"

/**
 * Property security filter for scripting/HTTP API property writes.
 *
 * Prevents untrusted callers (Lua scripts, HTTP API) from writing to
 * dangerous engine-internal properties. Only allows properties that are:
 * - Editable in the editor (CPF_Edit)
 * - Not disabled on instances (CPF_DisableEditOnInstance)
 * - Not private/protected native access
 * - Not network-replicated (unless caller has authority)
 * - On a UW-owned class (AUWPrimitive hierarchy)
 * - Not on the explicit denylist
 */
struct UEWORLDSCORE_API FUWPropertySecurity
{
	/**
	 * Check whether a property is safe to write via the scripting/HTTP API.
	 *
	 * @param Property         The FProperty to check
	 * @param OwnerObject      The UObject that owns the property (actor or component)
	 * @param bCallerHasAuthority  True if the caller is on the server / has net authority
	 * @param OutReason        If blocked, filled with the human-readable reason
	 * @return true if the property write should be allowed
	 */
	static bool IsPropertyWritable(
		const FProperty* Property,
		const UObject* OwnerObject,
		bool bCallerHasAuthority,
		FString& OutReason);

	/**
	 * Check whether an actor (or its owner, for components) is in the allowed
	 * class hierarchy for scripting property writes.
	 *
	 * @param OwnerObject  The UObject that owns the property (actor or component)
	 * @return true if the owner is a UW-managed class
	 */
	static bool IsOwnerAllowedForScripting(const UObject* OwnerObject);

	/** Property names that must NEVER be writable via scripting, regardless of flags. */
	static const TSet<FName>& GetDeniedPropertyNames();
};
