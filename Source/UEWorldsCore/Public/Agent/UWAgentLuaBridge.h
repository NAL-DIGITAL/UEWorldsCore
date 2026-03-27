// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UWAgentLuaBridge.generated.h"

struct lua_State;
class UUWLuaState;

/**
 * Lua bridge for UWAgentControlSubsystem.
 *
 * Registers two core functions on the 'uw' global table:
 *   uw.exec(command, params?)  -- execute any agent command
 *   uw.agent_commands(cat?)    -- list command schemas (optionally filtered by category)
 *
 * Also generates convenience shortcuts from the command registry:
 *   "player.jump"    -> uw.player_jump()
 *   "player.move_to" -> uw.player_move_to(...)
 *   "combat.attack"  -> uw.combat_attack(...)
 *
 * Usage from Lua:
 *   local r = uw.exec("player.jump")
 *   -- r = {success = true, message = "Jump triggered", data = ""}
 *
 *   local r = uw.exec("inventory.add_item", {item_id = "Sword_01", amount = 1})
 *
 *   local cmds = uw.agent_commands("player")  -- introspection
 *
 *   uw.player_jump()  -- convenience shortcut
 */
UCLASS()
class UEWORLDSCORE_API UUWAgentLuaBridge : public UObject
{
	GENERATED_BODY()

public:
	/**
	 * Register agent command Lua functions on an existing uw table.
	 * Call this AFTER UWLuaState::RegisterUWAPI so the 'uw' global already exists.
	 *
	 * @param InL  The internal lua_State from UUWLuaState
	 */
	static void RegisterLuaFunctions(lua_State* InL);

private:
	/** uw.exec(command_name, params_table?) — generic command execution */
	static int Lua_Exec(lua_State* L);

	/** uw.agent_commands(category?) — introspection, returns array of schema tables */
	static int Lua_AgentCommands(lua_State* L);

	/**
	 * Shared C closure for convenience shortcuts (e.g. uw.player_jump).
	 * The command name is stored as an upvalue (string at index lua_upvalueindex(1)).
	 * Positional args are mapped to the command's param schema in order.
	 */
	static int Lua_ShortcutDispatch(lua_State* L);

	/** Convert a Lua table at stack index to FUWAgentParams */
	static struct FUWAgentParams LuaTableToAgentParams(lua_State* L, int TableIndex);

	/** Push an FUWAgentResult as a Lua table {success, message, data} */
	static void PushAgentResult(lua_State* L, const struct FUWAgentResult& Result);

	/** Push an FUWAgentCommandSchema as a Lua table */
	static void PushCommandSchema(lua_State* L, const struct FUWAgentCommandSchema& Schema);
};
