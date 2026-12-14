// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class IUWLuaExtension;

/**
 * Which IUWLuaExtensions the `uw` table should carry.
 *
 * ── Why a process-wide registry rather than a member on UWLuaState ──
 *
 * Extensions come from plugin modules at startup; UWLuaState instances come and go, one per
 * mod or AI Editor session, and are created by code that has never heard of the plugin
 * providing the extension. Something has to outlive the states and be reachable without
 * one, and the registry is deliberately the smallest thing that can be: no Lua, no UObject,
 * no ownership.
 *
 * Lifetime is the registrant's. Unregister before destroying an extension - the thunk that
 * calls into it checks Contains() first, so a stale pointer is a Lua-level error and not a
 * crash, but that is a safety net and not a licence.
 */
class UEWORLDSCORE_API FUWLuaExtensionRegistry
{
public:
	/**
	 * @return false, with a warning, for a null extension, an empty or non-identifier table
	 *         name, a table name another extension already claims, or an extension that is
	 *         already registered. Refusing rather than replacing matches the HTTP route
	 *         provider: two owners of one name is a bug, and the second one silently winning
	 *         is a bug that hides.
	 */
	static bool Register(IUWLuaExtension* Extension);

	/** Removes it if present. Safe to call for something never registered. */
	static void Unregister(IUWLuaExtension* Extension);

	static bool Contains(const IUWLuaExtension* Extension);

	/** In registration order. */
	static TArray<IUWLuaExtension*> Get();

	/** Whether a table name is a plain Lua identifier: a letter or underscore followed by
	 *  letters, digits or underscores. A name that needs bracket syntax to reach from Lua
	 *  is not a name anyone would want. */
	static bool IsValidTableName(const FString& Name);
};
