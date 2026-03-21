// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWLuaState.h"
#include "Core/UWScriptingSubsystem.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameStateBase.h"
#include "ThirdParty/lua/lua.hpp"

DEFINE_LOG_CATEGORY_STATIC(LogUWLua, Log, All);

// Key in Lua registry to store our UWLuaState pointer
static const char* UW_STATE_REGISTRY_KEY = "UWLuaState";

UUWLuaState::UUWLuaState()
{
	// Default: disable IO and OS for security
	LuaLibsLoader.bLoadIO = false;
	LuaLibsLoader.bLoadOS = false;
	LuaLibsLoader.bLoadBase = true;
	LuaLibsLoader.bLoadCoroutine = true;
	LuaLibsLoader.bLoadTable = true;
	LuaLibsLoader.bLoadString = true;
	LuaLibsLoader.bLoadMath = true;
	LuaLibsLoader.bLoadDebug = false; // Disable debug lib for security
}

void UUWLuaState::LuaStateInit()
{
	Super::LuaStateInit();

	// Register our C API into the Lua VM
	lua_State* InternalL = GetInternalLuaState();
	if (InternalL)
	{
		RegisterUWAPI(InternalL);
	}
}

void UUWLuaState::RegisterUWAPI(lua_State* InL)
{
	// Store 'this' pointer in Lua registry for static callbacks
	lua_pushlightuserdata(InL, (void*)UW_STATE_REGISTRY_KEY);
	lua_pushlightuserdata(InL, this);
	lua_settable(InL, LUA_REGISTRYINDEX);

	// Create 'uw' global table
	lua_newtable(InL);

	// Register functions
	static const luaL_Reg UWFunctions[] = {
		{"spawn", Lua_Spawn},
		{"destroy", Lua_Destroy},
		{"move", Lua_Move},
		{"connect", Lua_Connect},
		{"signal", Lua_Signal},
		{"log", Lua_Log},
		{"warn", Lua_Warn},
		{"get_player_count", Lua_GetPlayerCount},
		{"get_variable", Lua_GetVariable},
		{"set_variable", Lua_SetVariable},
		{"get_time", Lua_GetTime},
		{"random", Lua_Random},
		{nullptr, nullptr}
	};

	luaL_setfuncs(InL, UWFunctions, 0);
	lua_setglobal(InL, "uw");

	UE_LOG(LogUWLua, Log, TEXT("UWLuaState: registered 'uw' API table with %d functions"), 12);
}

UUWLuaState* UUWLuaState::GetUWState(lua_State* L)
{
	lua_pushlightuserdata(L, (void*)UW_STATE_REGISTRY_KEY);
	lua_gettable(L, LUA_REGISTRYINDEX);
	UUWLuaState* State = static_cast<UUWLuaState*>(lua_touserdata(L, -1));
	lua_pop(L, 1);
	return State;
}

// === API Implementations ===

int UUWLuaState::Lua_Spawn(lua_State* L)
{
	const char* ClassPath = luaL_checkstring(L, 1);
	float X = static_cast<float>(luaL_checknumber(L, 2));
	float Y = static_cast<float>(luaL_checknumber(L, 3));
	float Z = static_cast<float>(luaL_checknumber(L, 4));

	UUWLuaState* State = GetUWState(L);
	if (!State) { lua_pushnil(L); return 1; }

	UWorld* World = State->GetWorld();
	if (!World) { lua_pushnil(L); return 1; }

	UGameInstance* GI = World->GetGameInstance();
	if (!GI) { lua_pushnil(L); return 1; }

	UUWScriptingSubsystem* Scripting = GI->GetSubsystem<UUWScriptingSubsystem>();
	if (!Scripting) { lua_pushnil(L); return 1; }

	AActor* Spawned = Scripting->SpawnPrimitive(FString(ClassPath), FVector(X, Y, Z));
	if (Spawned)
	{
		lua_pushstring(L, TCHAR_TO_UTF8(*Spawned->GetName()));
	}
	else
	{
		lua_pushnil(L);
	}
	return 1;
}

int UUWLuaState::Lua_Destroy(lua_State* L)
{
	const char* ActorID = luaL_checkstring(L, 1);

	UUWLuaState* State = GetUWState(L);
	if (!State) { lua_pushboolean(L, false); return 1; }

	UGameInstance* GI = State->GetWorld() ? State->GetWorld()->GetGameInstance() : nullptr;
	UUWScriptingSubsystem* Scripting = GI ? GI->GetSubsystem<UUWScriptingSubsystem>() : nullptr;

	lua_pushboolean(L, Scripting ? Scripting->DestroyActorByID(FString(ActorID)) : false);
	return 1;
}

int UUWLuaState::Lua_Move(lua_State* L)
{
	const char* ActorID = luaL_checkstring(L, 1);
	float X = static_cast<float>(luaL_checknumber(L, 2));
	float Y = static_cast<float>(luaL_checknumber(L, 3));
	float Z = static_cast<float>(luaL_checknumber(L, 4));

	UUWLuaState* State = GetUWState(L);
	if (!State) { lua_pushboolean(L, false); return 1; }

	UGameInstance* GI = State->GetWorld() ? State->GetWorld()->GetGameInstance() : nullptr;
	UUWScriptingSubsystem* Scripting = GI ? GI->GetSubsystem<UUWScriptingSubsystem>() : nullptr;

	lua_pushboolean(L, Scripting ? Scripting->SetActorLocation(FString(ActorID), FVector(X, Y, Z)) : false);
	return 1;
}

int UUWLuaState::Lua_Connect(lua_State* L)
{
	const char* SourceID = luaL_checkstring(L, 1);
	const char* TargetID = luaL_checkstring(L, 2);

	UUWLuaState* State = GetUWState(L);
	if (!State) { lua_pushboolean(L, false); return 1; }

	UGameInstance* GI = State->GetWorld() ? State->GetWorld()->GetGameInstance() : nullptr;
	UUWScriptingSubsystem* Scripting = GI ? GI->GetSubsystem<UUWScriptingSubsystem>() : nullptr;

	lua_pushboolean(L, Scripting ? Scripting->ConnectPrimitives(FString(SourceID), FString(TargetID)) : false);
	return 1;
}

int UUWLuaState::Lua_Signal(lua_State* L)
{
	const char* TargetID = luaL_checkstring(L, 1);
	const char* SignalName = luaL_checkstring(L, 2);
	float Value = lua_isnumber(L, 3) ? static_cast<float>(lua_tonumber(L, 3)) : 0.0f;

	UUWLuaState* State = GetUWState(L);
	if (!State) { lua_pushboolean(L, false); return 1; }

	UGameInstance* GI = State->GetWorld() ? State->GetWorld()->GetGameInstance() : nullptr;
	UUWScriptingSubsystem* Scripting = GI ? GI->GetSubsystem<UUWScriptingSubsystem>() : nullptr;

	lua_pushboolean(L, Scripting ? Scripting->SendSignal(FString(TargetID), FName(SignalName), Value) : false);
	return 1;
}

int UUWLuaState::Lua_Log(lua_State* L)
{
	const char* Message = luaL_checkstring(L, 1);
	UE_LOG(LogUWLua, Log, TEXT("[Lua] %s"), UTF8_TO_TCHAR(Message));
	return 0;
}

int UUWLuaState::Lua_Warn(lua_State* L)
{
	const char* Message = luaL_checkstring(L, 1);
	UE_LOG(LogUWLua, Warning, TEXT("[Lua] %s"), UTF8_TO_TCHAR(Message));
	return 0;
}

int UUWLuaState::Lua_GetPlayerCount(lua_State* L)
{
	UUWLuaState* State = GetUWState(L);
	if (!State || !State->GetWorld()) { lua_pushinteger(L, 0); return 1; }

	UGameInstance* GI = State->GetWorld()->GetGameInstance();
	UUWScriptingSubsystem* Scripting = GI ? GI->GetSubsystem<UUWScriptingSubsystem>() : nullptr;

	lua_pushinteger(L, Scripting ? Scripting->GetPlayerCount() : 0);
	return 1;
}

int UUWLuaState::Lua_GetVariable(lua_State* L)
{
	const char* Key = luaL_checkstring(L, 1);
	float Default = lua_isnumber(L, 2) ? static_cast<float>(lua_tonumber(L, 2)) : 0.0f;

	UUWLuaState* State = GetUWState(L);
	if (!State) { lua_pushnumber(L, Default); return 1; }

	UGameInstance* GI = State->GetWorld() ? State->GetWorld()->GetGameInstance() : nullptr;
	UUWScriptingSubsystem* Scripting = GI ? GI->GetSubsystem<UUWScriptingSubsystem>() : nullptr;

	lua_pushnumber(L, Scripting ? Scripting->GetGameVariable(FName(Key), Default) : Default);
	return 1;
}

int UUWLuaState::Lua_SetVariable(lua_State* L)
{
	const char* Key = luaL_checkstring(L, 1);
	float Value = static_cast<float>(luaL_checknumber(L, 2));

	UUWLuaState* State = GetUWState(L);
	if (!State) return 0;

	UGameInstance* GI = State->GetWorld() ? State->GetWorld()->GetGameInstance() : nullptr;
	UUWScriptingSubsystem* Scripting = GI ? GI->GetSubsystem<UUWScriptingSubsystem>() : nullptr;

	if (Scripting) Scripting->SetGameVariable(FName(Key), Value);
	return 0;
}

int UUWLuaState::Lua_GetTime(lua_State* L)
{
	UUWLuaState* State = GetUWState(L);
	if (!State || !State->GetWorld()) { lua_pushnumber(L, 0); return 1; }

	lua_pushnumber(L, State->GetWorld()->GetTimeSeconds());
	return 1;
}

int UUWLuaState::Lua_Random(lua_State* L)
{
	float Min = static_cast<float>(luaL_checknumber(L, 1));
	float Max = static_cast<float>(luaL_checknumber(L, 2));
	lua_pushnumber(L, FMath::RandRange(Min, Max));
	return 1;
}
