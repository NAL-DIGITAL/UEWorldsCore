// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "LuaState.h"
#include "UWLuaState.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLuaExecutionResult, bool, bSuccess, const FString&, ResultOrError);

/**
 * NALWorlds custom Lua state — the complete AI Editor + modding runtime.
 *
 * Registers the 'uw' global table with ~35 functions covering:
 * - World manipulation (spawn, destroy, move, rotate, scale)
 * - Actor properties (get/set via UE reflection)
 * - Signal system (connect, disconnect, send)
 * - Scene queries (find actors, radius search, class filter)
 * - Game state (variables, player count, game mode, time)
 * - Undo/redo
 * - Context (camera location/rotation)
 * - Progress reporting (for AI Editor streaming UI)
 * - Debug (log, warn)
 *
 * Security: IO/OS/Debug libs disabled. Only uw.* functions accessible.
 * Isolation: Each mod/session gets own UWLuaState instance.
 *
 * Usage from Lua:
 *   local id = uw.spawn("/Script/UWObjects.UWSwitch", 100, 0, 50)
 *   uw.rotate(id, 0, 45, 0)
 *   uw.set_property(id, "SwitchType", "Toggle")
 *   uw.connect(id, "Door_1")
 *   uw.progress("Switch configured!")
 */
UCLASS(Blueprintable)
class UEWORLDSCORE_API UUWLuaState : public ULuaState
{
	GENERATED_BODY()

public:
	UUWLuaState();

	// --- Security ---

	/** Allow IO library in Lua (DANGEROUS — only for trusted internal scripts). Read-only after construction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Lua|Security")
	bool bAllowIO = false;

	/** Allow OS library in Lua (DANGEROUS — only for trusted internal scripts). Read-only after construction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Lua|Security")
	bool bAllowOS = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Lua|Security", meta = (ClampMin = "0"))
	float MaxExecutionTime = 5.0f;

	/** Preemptive bytecode instruction quota per ExecuteLuaString call (0 = unlimited).
	 *  Checked every 500 instructions via LUA_MASKCOUNT so infinite loops abort in milliseconds
	 *  instead of stalling the GameThread until MaxExecutionTime expires. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Lua|Security", meta = (ClampMin = "0"))
	int32 MaxInstructionsPerExecution = 500000;

	/** Maximum Lua VM heap usage in KB before the hook aborts the script (0 = unlimited). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Lua|Security", meta = (ClampMin = "0"))
	int32 MaxMemoryKB = 16 * 1024;

	/** Maximum actors a single Lua execution can spawn (legacy — kept for back-compat). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Lua|Security", meta = (ClampMin = "1"))
	int32 MaxSpawnsPerExecution = 100;

	/** Maximum actors that can be spawned per real-world second (rolling window).
	 *  Replaces per-execution counter so that scheduled scripts can't reset by
	 *  re-entering ExecuteLuaString in a tight loop. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Lua|Security", meta = (ClampMin = "1"))
	int32 MaxSpawnsPerSecond = 100;

	/** Tracks spawns during current execution for rate limiting */
	int32 SpawnsThisExecution = 0;

	/** Rolling per-second spawn counter (server-time based). */
	int32 SpawnsThisSecond = 0;
	double SpawnsCounterResetTime = 0.0;

	/** Try to consume one spawn slot under the per-second budget. Returns true if allowed. */
	bool TryConsumeSpawnBudget();

	/** Seed the per-VM deterministic PRNG used by uw.random() for replayable worlds. */
	UFUNCTION(BlueprintCallable, Category = "UW|Lua")
	void SetRandomSeed(int32 NewSeed) { DeterministicRng.Initialize(NewSeed); }

	/** Per-VM deterministic RNG stream backing uw.random(min, max). */
	FRandomStream DeterministicRng = FRandomStream(1337);

	// --- Execution ---

	/** Execute a Lua code string. Returns true on success, error message on failure. */
	UFUNCTION(BlueprintCallable, Category = "UW|Lua")
	bool ExecuteLuaString(const FString& Code, FString& OutError);

	/**
	 * Restore the global environment to its pristine, post-init sandbox state.
	 *
	 * LuaMachine reuses a single UUWLuaState for the lifetime of a session, so globals
	 * set (or maliciously overwritten) by one execute_lua call would otherwise leak into
	 * the next. Call this before each untrusted execution to guarantee a clean slate:
	 *   - reloads the configured standard libraries (restores base globals such as
	 *     pairs/print/pcall/tostring and the string/table/math/coroutine tables that a
	 *     prior script may have clobbered);
	 *   - re-applies the security hardening (nils load/loadstring/dofile/loadfile/require/
	 *     package/module and strips string.dump);
	 *   - rebuilds the 'uw' table from fresh C++ bindings (so a script that monkey-patched
	 *     uw.spawn or replaced the whole table cannot affect later requests).
	 *
	 * NOTE: user-defined plain globals (e.g. `foo = 1`) are NOT individually scrubbed —
	 * resetting the well-known surfaces above closes every capability path. Plain data
	 * globals carry no privilege and are overwritten/ignored by subsequent scripts.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Lua")
	void ResetGlobals();

	/** Event fired after each execution */
	UPROPERTY(BlueprintAssignable, Category = "UW|Lua")
	FOnLuaExecutionResult OnExecutionResult;

protected:
	virtual void LuaStateInit() override;

private:
	/** Reload the standard libraries enabled in LuaLibsLoader (base/string/table/math/
	 *  coroutine/utf8). luaL_requiref with glb=1 rebuilds each library table fresh and
	 *  reassigns the corresponding global, undoing any overwrite of stdlib functions.
	 *  Re-introduces 'package'/'load'/'string.dump' which ApplySandbox then re-strips. */
	void ReloadConfiguredLibs(lua_State* InL);

	/** Apply the full sandbox to a (re)loaded global environment: nil out the forbidden
	 *  loader globals, strip string.dump, then (re)register the fresh 'uw' table.
	 *  Shared by LuaStateInit (first-time) and ResetGlobals (per-execution). */
	void ApplySandbox(lua_State* InL);

	void RegisterUWAPI(lua_State* InL);

	/** Adds one sub-table per registered IUWLuaExtension to the `uw` table on top of the
	 *  stack. A table name that collides with a core uw function is refused, not merged. */
	void RegisterLuaExtensions(lua_State* InL);

	/** The one C function behind every extension function. Its two upvalues are the
	 *  extension pointer and the function name, so one thunk serves all of them. */
	static int Lua_ExtensionThunk(lua_State* L);

	// === World Manipulation (12 existing → kept, 4 new) ===
	static int Lua_Spawn(lua_State* L);
	static int Lua_Destroy(lua_State* L);
	static int Lua_Move(lua_State* L);
	static int Lua_Rotate(lua_State* L);         // NEW
	static int Lua_Scale(lua_State* L);           // NEW
	static int Lua_SetProperty(lua_State* L);     // NEW
	static int Lua_GetProperty(lua_State* L);     // NEW

	// === Signals ===
	static int Lua_Connect(lua_State* L);
	static int Lua_Disconnect(lua_State* L);      // NEW
	static int Lua_Signal(lua_State* L);

	// === Queries ===
	static int Lua_GetActors(lua_State* L);       // NEW
	static int Lua_GetActorsInRadius(lua_State* L);// NEW
	static int Lua_FindActor(lua_State* L);       // NEW
	static int Lua_GetActorClass(lua_State* L);   // NEW
	static int Lua_GetLocation(lua_State* L);     // NEW
	static int Lua_GetRotation(lua_State* L);     // NEW

	// === Game State ===
	static int Lua_GetPlayerCount(lua_State* L);
	static int Lua_GetVariable(lua_State* L);
	static int Lua_SetVariable(lua_State* L);
	static int Lua_GetTime(lua_State* L);
	static int Lua_SetGameMode(lua_State* L);     // NEW

	// === Context ===
	static int Lua_GetCameraLocation(lua_State* L);  // NEW
	static int Lua_GetCameraRotation(lua_State* L);  // NEW

	// === Undo/Redo ===
	static int Lua_Undo(lua_State* L);            // NEW
	static int Lua_Redo(lua_State* L);            // NEW

	// === Progress ===
	static int Lua_Progress(lua_State* L);

	// === Asset Discovery ===
	static int Lua_GetSpawnableClasses(lua_State* L);  // NEW
	static int Lua_GetClassProperties(lua_State* L);   // NEW
	static int Lua_FindAssets(lua_State* L);            // NEW

	// === Debug ===
	static int Lua_Log(lua_State* L);
	static int Lua_Warn(lua_State* L);
	static int Lua_Seed(lua_State* L);
	static int Lua_Random(lua_State* L);

	// === Helper ===
	static UUWLuaState* GetUWState(lua_State* L);
};
