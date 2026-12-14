// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * Interface for plugins to add a sub-table of functions to the sandboxed `uw` Lua table.
 * Implement it, then call FUWLuaExtensionRegistry::Register(this); every UWLuaState built
 * after that point exposes the functions as `uw.<table>.<function>`.
 *
 * The counterpart of IUWHttpRouteProvider, and deliberately the same shape: a plugin brings
 * its own surface, the core owns the transport.
 *
 * ── Why this carries strings and not lua_CFunction ──
 *
 * LuaMachine is a PRIVATE dependency of UEWorldsCore, so no other module can include
 * UWLuaState.h or any Lua header at all. A seam typed in Lua terms would therefore be a
 * seam nobody outside this module could implement. Everything crosses as strings, and the
 * marshalling - argument conversion, error convention, the sandbox - stays in one owner.
 *
 * ── The calling convention on the Lua side ──
 *
 *   local json = uw.life.get_chapter()          -- CallFunction returned true
 *   local ok, err = uw.life.add_tag("")         -- returned false: ok is nil, err is the message
 *
 * A function that succeeds returns exactly one value; one that fails returns nil and a
 * message, which is what `assert(uw.life.add_tag(x))` expects.
 */
class UEWORLDSCORE_API IUWLuaExtension
{
public:
	virtual ~IUWLuaExtension() = default;

	/** The sub-table's name under `uw`. "life" makes uw.life.*. Must be a plain identifier
	 *  and must not collide with an existing uw function or another extension. */
	virtual FString GetTableName() const = 0;

	/** Every function name this extension answers to. Anything not listed here is not
	 *  reachable from Lua at all, so the surface is what this returns and nothing more. */
	virtual TArray<FString> GetFunctionNames() const = 0;

	/**
	 * Run one call.
	 *
	 * @param FunctionName  one of GetFunctionNames(); an unlisted name never arrives here.
	 * @param Args          the Lua arguments in order, converted to strings. A boolean
	 *                      arrives as "true"/"false", a number as its Lua string form, and
	 *                      nil as an empty string. Tables and functions are refused before
	 *                      this is called.
	 * @param OutResult     on success, the single value the script receives; on failure,
	 *                      the message it receives as the second return value.
	 * @return true on success.
	 */
	virtual bool CallFunction(const FString& FunctionName, const TArray<FString>& Args,
	                          FString& OutResult) const = 0;

	/**
	 * How the AI Editor describes this table to the model.
	 *
	 * UWLuaContextProvider::GetAPIReference() is the ONLY thing an LLM session is told
	 * about the uw API, so a function that is not named here does not exist as far as the
	 * AI Editor is concerned - it can be called, but nothing will ever call it.
	 *
	 * The default lists the bare names, which is enough to reach a function and not enough
	 * to use it well. An extension that wants the model to succeed should override with
	 * real signatures and a worked example.
	 */
	virtual TArray<FString> GetApiReferenceLines() const
	{
		TArray<FString> Lines;
		for (const FString& Name : GetFunctionNames())
		{
			Lines.Add(FString::Printf(TEXT("  uw.%s.%s(...)"), *GetTableName(), *Name));
		}
		return Lines;
	}
};
