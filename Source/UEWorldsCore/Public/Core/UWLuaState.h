// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "LuaState.h"
#include "UWLuaState.generated.h"

/**
 * NALWorlds custom Lua state — provides the sandboxed modding API.
 *
 * Inherits from LuaMachine's ULuaState and registers NALWorlds-specific
 * global functions and tables accessible from Lua scripts.
 *
 * Security model:
 * - IO and OS libs disabled by default (no file/network access)
 * - Only approved NALWorlds API exposed (spawn, signals, game state)
 * - Each world/mod gets its own UWLuaState instance (isolation)
 *
 * Usage from Lua:
 *   -- Spawn a switch at position (100, 0, 50)
 *   local switch = uw.spawn("/Script/UWObjects.UWSwitch", 100, 0, 50)
 *
 *   -- Connect switch to door
 *   uw.connect(switch, "Door_1")
 *
 *   -- Listen for signals
 *   uw.on_signal("Switch_1", "Activated", function()
 *       uw.log("Switch activated!")
 *   end)
 *
 *   -- Game state
 *   local players = uw.get_player_count()
 *   uw.set_variable("score_limit", 100)
 *
 *   -- Delayed execution
 *   uw.delay(3.0, function()
 *       uw.log("3 seconds later!")
 *   end)
 */
UCLASS(Blueprintable)
class UEWORLDSCORE_API UUWLuaState : public ULuaState
{
	GENERATED_BODY()

public:
	UUWLuaState();

	/** Whether to load IO library (DISABLED by default for security) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Lua|Security")
	bool bAllowIO = false;

	/** Whether to load OS library (DISABLED by default for security) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Lua|Security")
	bool bAllowOS = false;

	/** Maximum execution time in seconds before timeout (0 = no limit) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Lua|Security", meta = (ClampMin = "0"))
	float MaxExecutionTime = 5.0f;

protected:
	/**
	 * Called by LuaMachine after the Lua VM is created.
	 * Registers all NALWorlds API functions into the 'uw' global table.
	 */
	virtual void LuaStateInit() override;

private:
	/** Register the 'uw' namespace with all API functions */
	void RegisterUWAPI(lua_State* InL);

	// === C function callbacks for Lua ===

	/** uw.spawn(class_path, x, y, z) -> actor_id */
	static int Lua_Spawn(lua_State* L);

	/** uw.destroy(actor_id) -> bool */
	static int Lua_Destroy(lua_State* L);

	/** uw.move(actor_id, x, y, z) -> bool */
	static int Lua_Move(lua_State* L);

	/** uw.connect(source_id, target_id) -> bool */
	static int Lua_Connect(lua_State* L);

	/** uw.signal(target_id, signal_name, value?) */
	static int Lua_Signal(lua_State* L);

	/** uw.log(message) */
	static int Lua_Log(lua_State* L);

	/** uw.warn(message) */
	static int Lua_Warn(lua_State* L);

	/** uw.get_player_count() -> int */
	static int Lua_GetPlayerCount(lua_State* L);

	/** uw.get_variable(key, default?) -> number */
	static int Lua_GetVariable(lua_State* L);

	/** uw.set_variable(key, value) */
	static int Lua_SetVariable(lua_State* L);

	/** uw.get_time() -> number (world time in seconds) */
	static int Lua_GetTime(lua_State* L);

	/** uw.random(min, max) -> number */
	static int Lua_Random(lua_State* L);

	/** Helper: get the UWLuaState from the Lua registry */
	static UUWLuaState* GetUWState(lua_State* L);
};
