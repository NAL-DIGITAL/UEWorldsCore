// Copyright NALWorlds Team. All Rights Reserved.

#include "Agent/UWAgentLuaBridge.h"
#include "Agent/UWAgentControlSubsystem.h"
#include "Agent/UWAgentTypes.h"
#include "Core/UWLuaState.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "ThirdParty/lua/lua.hpp"

DEFINE_LOG_CATEGORY_STATIC(LogUWAgentLua, Log, All);

// Registry key to look up UUWLuaState* — matches UWLuaState.cpp
static const char* UW_AGENT_STATE_REGISTRY_KEY = "UWLuaState";

// ============================================================================
// Helpers
// ============================================================================

/** Retrieve UUWLuaState pointer from Lua registry (same key used by UWLuaState.cpp) */
static UUWLuaState* GetUWStateFromLua(lua_State* L)
{
	lua_pushlightuserdata(L, (void*)UW_AGENT_STATE_REGISTRY_KEY);
	lua_gettable(L, LUA_REGISTRYINDEX);
	UUWLuaState* State = static_cast<UUWLuaState*>(lua_touserdata(L, -1));
	lua_pop(L, 1);
	return State;
}

/** Retrieve the UUWAgentControlSubsystem from the game instance */
static UUWAgentControlSubsystem* GetAgentSubsystem(lua_State* L)
{
	UUWLuaState* State = GetUWStateFromLua(L);
	if (!State || !State->GetWorld())
	{
		return nullptr;
	}
	UGameInstance* GI = State->GetWorld()->GetGameInstance();
	return GI ? GI->GetSubsystem<UUWAgentControlSubsystem>() : nullptr;
}

// ============================================================================
// Registration
// ============================================================================

void UUWAgentLuaBridge::RegisterLuaFunctions(lua_State* InL)
{
	if (!InL)
	{
		return;
	}

	// Get the existing 'uw' global table
	lua_getglobal(InL, "uw");
	if (!lua_istable(InL, -1))
	{
		lua_pop(InL, 1);
		UE_LOG(LogUWAgentLua, Warning, TEXT("UWAgentLuaBridge: 'uw' table not found — agent commands not registered"));
		return;
	}

	// Register uw.exec
	lua_pushcfunction(InL, Lua_Exec);
	lua_setfield(InL, -2, "exec");

	// Register uw.agent_commands
	lua_pushcfunction(InL, Lua_AgentCommands);
	lua_setfield(InL, -2, "agent_commands");

	int32 ShortcutCount = 0;

	// Register convenience shortcuts from the agent command registry.
	// We need the subsystem for introspection. The UWLuaState pointer is
	// already stored in the registry by RegisterUWAPI.
	UUWLuaState* State = GetUWStateFromLua(InL);
	if (State && State->GetWorld())
	{
		UGameInstance* GI = State->GetWorld()->GetGameInstance();
		UUWAgentControlSubsystem* AgentSub = GI ? GI->GetSubsystem<UUWAgentControlSubsystem>() : nullptr;
		if (AgentSub)
		{
			TArray<FUWAgentCommandSchema> AllCommands = AgentSub->GetAvailableCommands();
			for (const FUWAgentCommandSchema& Schema : AllCommands)
			{
				// Convert "player.jump" -> "player_jump", "inventory.add_item" -> "inventory_add_item"
				FString LuaName = Schema.Name;
				LuaName.ReplaceCharInline(TEXT('.'), TEXT('_'));

				// Push the command name as an upvalue for the closure
				lua_pushstring(InL, TCHAR_TO_UTF8(*Schema.Name));
				lua_pushcclosure(InL, Lua_ShortcutDispatch, 1);
				lua_setfield(InL, -2, TCHAR_TO_UTF8(*LuaName));
				ShortcutCount++;
			}
		}
	}

	lua_pop(InL, 1); // pop 'uw' table

	UE_LOG(LogUWAgentLua, Log, TEXT("UWAgentLuaBridge: registered uw.exec, uw.agent_commands + %d shortcuts"), ShortcutCount);
}

// ============================================================================
// Lua -> FUWAgentParams conversion
// ============================================================================

FUWAgentParams UUWAgentLuaBridge::LuaTableToAgentParams(lua_State* L, int TableIndex)
{
	FUWAgentParams Params;

	if (!lua_istable(L, TableIndex))
	{
		return Params;
	}

	// Normalize to absolute index
	if (TableIndex < 0)
	{
		TableIndex = lua_gettop(L) + TableIndex + 1;
	}

	lua_pushnil(L); // first key
	while (lua_next(L, TableIndex) != 0)
	{
		// key at -2, value at -1
		// IMPORTANT: Do NOT call lua_tostring on the key directly — it modifies
		// the value in place and breaks lua_next iteration. Check type first.
		FString Key;
		if (lua_type(L, -2) == LUA_TSTRING)
		{
			Key = UTF8_TO_TCHAR(lua_tostring(L, -2));
		}
		else if (lua_type(L, -2) == LUA_TNUMBER)
		{
			// Numeric keys — convert index to string without modifying stack
			Key = FString::Printf(TEXT("%d"), static_cast<int32>(lua_tointeger(L, -2)));
		}

		FString Value;
		if (lua_type(L, -1) == LUA_TSTRING)
		{
			Value = UTF8_TO_TCHAR(lua_tostring(L, -1));
		}
		else if (lua_type(L, -1) == LUA_TNUMBER)
		{
			Value = FString::SanitizeFloat(lua_tonumber(L, -1));
		}
		else if (lua_type(L, -1) == LUA_TBOOLEAN)
		{
			Value = lua_toboolean(L, -1) ? TEXT("true") : TEXT("false");
		}
		else if (lua_type(L, -1) == LUA_TNIL)
		{
			Value = TEXT("");
		}

		if (!Key.IsEmpty())
		{
			Params.Values.Add(Key, Value);
		}

		lua_pop(L, 1); // pop value, keep key for next iteration
	}

	return Params;
}

// ============================================================================
// Push result/schema to Lua
// ============================================================================

void UUWAgentLuaBridge::PushAgentResult(lua_State* L, const FUWAgentResult& Result)
{
	lua_newtable(L);

	lua_pushboolean(L, Result.bSuccess);
	lua_setfield(L, -2, "success");

	lua_pushstring(L, TCHAR_TO_UTF8(*Result.Message));
	lua_setfield(L, -2, "message");

	lua_pushstring(L, TCHAR_TO_UTF8(*Result.Data));
	lua_setfield(L, -2, "data");
}

void UUWAgentLuaBridge::PushCommandSchema(lua_State* L, const FUWAgentCommandSchema& Schema)
{
	lua_newtable(L);

	lua_pushstring(L, TCHAR_TO_UTF8(*Schema.Name));
	lua_setfield(L, -2, "name");

	lua_pushstring(L, TCHAR_TO_UTF8(*Schema.Category));
	lua_setfield(L, -2, "category");

	lua_pushstring(L, TCHAR_TO_UTF8(*Schema.Description));
	lua_setfield(L, -2, "description");

	// Params array
	lua_newtable(L);
	for (int32 i = 0; i < Schema.Params.Num(); i++)
	{
		lua_pushinteger(L, i + 1);

		lua_newtable(L);
		lua_pushstring(L, TCHAR_TO_UTF8(*Schema.Params[i].Name));
		lua_setfield(L, -2, "name");
		lua_pushstring(L, TCHAR_TO_UTF8(*Schema.Params[i].Type));
		lua_setfield(L, -2, "type");
		lua_pushstring(L, TCHAR_TO_UTF8(*Schema.Params[i].Description));
		lua_setfield(L, -2, "description");
		lua_pushboolean(L, Schema.Params[i].bRequired);
		lua_setfield(L, -2, "required");
		lua_pushstring(L, TCHAR_TO_UTF8(*Schema.Params[i].DefaultValue));
		lua_setfield(L, -2, "default");

		lua_settable(L, -3); // params[i+1] = param_table
	}
	lua_setfield(L, -2, "params");
}

// ============================================================================
// uw.exec(command_name, params_table?)
// ============================================================================

int UUWAgentLuaBridge::Lua_Exec(lua_State* L)
{
	const char* CommandName = luaL_checkstring(L, 1);

	UUWAgentControlSubsystem* AgentSub = GetAgentSubsystem(L);
	if (!AgentSub)
	{
		lua_newtable(L);
		lua_pushboolean(L, false);
		lua_setfield(L, -2, "success");
		lua_pushstring(L, "Agent control subsystem not available");
		lua_setfield(L, -2, "message");
		lua_pushstring(L, "");
		lua_setfield(L, -2, "data");
		return 1;
	}

	// Parse optional params table (arg 2)
	FUWAgentParams Params;
	if (lua_gettop(L) >= 2 && lua_istable(L, 2))
	{
		Params = LuaTableToAgentParams(L, 2);
	}

	FUWAgentResult Result = AgentSub->ExecuteCommand(FString(UTF8_TO_TCHAR(CommandName)), Params);
	PushAgentResult(L, Result);
	return 1;
}

// ============================================================================
// uw.agent_commands(category?)
// ============================================================================

int UUWAgentLuaBridge::Lua_AgentCommands(lua_State* L)
{
	UUWAgentControlSubsystem* AgentSub = GetAgentSubsystem(L);
	if (!AgentSub)
	{
		lua_newtable(L); // return empty table
		return 1;
	}

	TArray<FUWAgentCommandSchema> Commands;
	if (lua_gettop(L) >= 1 && lua_isstring(L, 1))
	{
		FString Category = UTF8_TO_TCHAR(lua_tostring(L, 1));
		Commands = AgentSub->GetCommandsByCategory(Category);
	}
	else
	{
		Commands = AgentSub->GetAvailableCommands();
	}

	lua_newtable(L);
	for (int32 i = 0; i < Commands.Num(); i++)
	{
		lua_pushinteger(L, i + 1);
		PushCommandSchema(L, Commands[i]);
		lua_settable(L, -3);
	}

	return 1;
}

// ============================================================================
// Convenience shortcut dispatcher (C closure with command name as upvalue)
// ============================================================================

int UUWAgentLuaBridge::Lua_ShortcutDispatch(lua_State* L)
{
	// Retrieve the command name from the closure's first upvalue
	const char* CommandNameUTF8 = lua_tostring(L, lua_upvalueindex(1));
	if (!CommandNameUTF8)
	{
		return luaL_error(L, "agent shortcut: missing command name upvalue");
	}
	FString CommandName = UTF8_TO_TCHAR(CommandNameUTF8);

	UUWAgentControlSubsystem* AgentSub = GetAgentSubsystem(L);
	if (!AgentSub)
	{
		lua_newtable(L);
		lua_pushboolean(L, false);
		lua_setfield(L, -2, "success");
		lua_pushstring(L, "Agent control subsystem not available");
		lua_setfield(L, -2, "message");
		lua_pushstring(L, "");
		lua_setfield(L, -2, "data");
		return 1;
	}

	FUWAgentParams Params;
	int NumArgs = lua_gettop(L);

	if (NumArgs == 1 && lua_istable(L, 1))
	{
		// Single table argument — treat as named params
		Params = LuaTableToAgentParams(L, 1);
	}
	else if (NumArgs > 0)
	{
		// Positional arguments — map to param schema in order.
		// Look up the command schema to get param names.
		TArray<FUWAgentCommandSchema> AllCommands = AgentSub->GetAvailableCommands();
		const FUWAgentCommandSchema* Schema = nullptr;
		for (const FUWAgentCommandSchema& Cmd : AllCommands)
		{
			if (Cmd.Name == CommandName)
			{
				Schema = &Cmd;
				break;
			}
		}

		if (Schema)
		{
			int32 ParamCount = FMath::Min(NumArgs, Schema->Params.Num());
			for (int32 i = 0; i < ParamCount; i++)
			{
				int ArgIdx = i + 1; // Lua stack is 1-based
				FString Value;
				int ArgType = lua_type(L, ArgIdx);
				if (ArgType == LUA_TSTRING)
				{
					Value = UTF8_TO_TCHAR(lua_tostring(L, ArgIdx));
				}
				else if (ArgType == LUA_TNUMBER)
				{
					Value = FString::SanitizeFloat(lua_tonumber(L, ArgIdx));
				}
				else if (ArgType == LUA_TBOOLEAN)
				{
					Value = lua_toboolean(L, ArgIdx) ? TEXT("true") : TEXT("false");
				}
				Params.Values.Add(Schema->Params[i].Name, Value);
			}
		}
		else
		{
			// Schema not found — map positional args as "1", "2", "3"...
			for (int32 i = 0; i < NumArgs; i++)
			{
				int ArgIdx = i + 1;
				FString Value;
				int ArgType = lua_type(L, ArgIdx);
				if (ArgType == LUA_TSTRING)
				{
					Value = UTF8_TO_TCHAR(lua_tostring(L, ArgIdx));
				}
				else if (ArgType == LUA_TNUMBER)
				{
					Value = FString::SanitizeFloat(lua_tonumber(L, ArgIdx));
				}
				else if (ArgType == LUA_TBOOLEAN)
				{
					Value = lua_toboolean(L, ArgIdx) ? TEXT("true") : TEXT("false");
				}
				Params.Values.Add(FString::Printf(TEXT("%d"), i + 1), Value);
			}
		}
	}

	FUWAgentResult Result = AgentSub->ExecuteCommand(CommandName, Params);
	PushAgentResult(L, Result);
	return 1;
}
