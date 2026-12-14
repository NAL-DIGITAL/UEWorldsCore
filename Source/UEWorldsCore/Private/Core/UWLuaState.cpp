// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWLuaState.h"
#include "Core/UWScriptingSubsystem.h"
#include "Core/UWClassAllowlist.h"
#include "Core/IUWLuaExtension.h"
#include "Core/UWLuaExtensionRegistry.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"
#include "ThirdParty/lua/lua.hpp"

DEFINE_LOG_CATEGORY_STATIC(LogUWLua, Log, All);

static const char* UW_STATE_REGISTRY_KEY = "UWLuaState";

// Helper macro to reduce boilerplate for getting scripting subsystem
#define GET_SCRIPTING(VarName) \
	UUWLuaState* _State = GetUWState(L); \
	if (!_State || !_State->GetWorld()) { lua_pushnil(L); return 1; } \
	UGameInstance* _GI = _State->GetWorld()->GetGameInstance(); \
	UUWScriptingSubsystem* VarName = _GI ? _GI->GetSubsystem<UUWScriptingSubsystem>() : nullptr; \
	if (!VarName) { lua_pushnil(L); return 1; }

UUWLuaState::UUWLuaState()
{
	LuaLibsLoader.bLoadIO = false;
	LuaLibsLoader.bLoadOS = false;
	LuaLibsLoader.bLoadBase = true;
	LuaLibsLoader.bLoadCoroutine = true;
	LuaLibsLoader.bLoadTable = true;
	LuaLibsLoader.bLoadString = true;
	LuaLibsLoader.bLoadMath = true;
	LuaLibsLoader.bLoadDebug = false;
	// SECURITY: never expose loadstring/load/dofile/loadfile/require/package globals,
	// and strip string.dump (bytecode dump → loadstring escape). Done after lib load
	// in LuaStateInit (see hardening block at the end of that method).
	LuaLibsLoader.bLoadString = true; // keep string.* but we'll nil out string.dump below
}

bool UUWLuaState::TryConsumeSpawnBudget()
{
	const double Now = FPlatformTime::Seconds();
	if (SpawnsCounterResetTime == 0.0 || (Now - SpawnsCounterResetTime) >= 1.0)
	{
		SpawnsCounterResetTime = Now;
		SpawnsThisSecond = 0;
	}
	if (SpawnsThisSecond >= MaxSpawnsPerSecond)
	{
		return false;
	}
	++SpawnsThisSecond;
	return true;
}

void UUWLuaState::LuaStateInit()
{
	Super::LuaStateInit();
	lua_State* InternalL = GetInternalLuaState();
	if (InternalL)
	{
		// First-time seal. Uses the exact same path as ResetGlobals so the two never
		// drift: register the 'uw' table, nil forbidden globals, strip string.dump.
		// (Libraries are already loaded by Super::LuaStateInit per LuaLibsLoader.)
		ApplySandbox(InternalL);
	}
}

// Registry keys for execution safety quotas
static const char* UW_DEADLINE_REGISTRY_KEY = "UW_ExecDeadline";
static const char* UW_INSTR_COUNT_REGISTRY_KEY = "UW_ExecInstrCount";
static const char* UW_INSTR_LIMIT_REGISTRY_KEY = "UW_ExecInstrLimit";
static const char* UW_MEM_LIMIT_REGISTRY_KEY = "UW_ExecMemLimitKB";

static constexpr int32 UW_LUA_HOOK_STEP = 500;

/** Hook function called every UW_LUA_HOOK_STEP Lua instructions to enforce:
 *  1. Preemptive instruction-count budget (stops infinite loops in milliseconds)
 *  2. Wall-clock execution timeout
 *  3. Per-VM memory budget
 *  Aborts cleanly via luaL_error on violation. */
static void UWLuaTimeoutHook(lua_State* L, lua_Debug* /*ar*/)
{
	// 1. Instruction budget
	lua_pushstring(L, UW_INSTR_LIMIT_REGISTRY_KEY);
	lua_gettable(L, LUA_REGISTRYINDEX);
	const lua_Integer InstrLimit = lua_isinteger(L, -1) ? lua_tointeger(L, -1) : 0;
	lua_pop(L, 1);

	if (InstrLimit > 0)
	{
		lua_pushstring(L, UW_INSTR_COUNT_REGISTRY_KEY);
		lua_gettable(L, LUA_REGISTRYINDEX);
		const lua_Integer NewCount = (lua_isinteger(L, -1) ? lua_tointeger(L, -1) : 0) + UW_LUA_HOOK_STEP;
		lua_pop(L, 1);

		lua_pushstring(L, UW_INSTR_COUNT_REGISTRY_KEY);
		lua_pushinteger(L, NewCount);
		lua_settable(L, LUA_REGISTRYINDEX);

		if (NewCount > InstrLimit)
		{
			luaL_error(L, "CPU instruction quota exceeded (%d > %d instructions)",
				static_cast<int>(NewCount), static_cast<int>(InstrLimit));
		}
	}

	// 2. Wall-clock deadline
	lua_pushstring(L, UW_DEADLINE_REGISTRY_KEY);
	lua_gettable(L, LUA_REGISTRYINDEX);
	if (lua_isnumber(L, -1))
	{
		const double Deadline = lua_tonumber(L, -1);
		lua_pop(L, 1);
		if (Deadline > 0.0 && FPlatformTime::Seconds() >= Deadline)
		{
			luaL_error(L, "Execution timeout exceeded");
		}
	}
	else
	{
		lua_pop(L, 1);
	}

	// 3. Memory budget: lua_gc(L, LUA_GCCOUNT, 0) returns total bytes / 1024 (KB).
	lua_pushstring(L, UW_MEM_LIMIT_REGISTRY_KEY);
	lua_gettable(L, LUA_REGISTRYINDEX);
	const int32 MemLimitKB = lua_isinteger(L, -1) ? static_cast<int32>(lua_tointeger(L, -1)) : 0;
	lua_pop(L, 1);

	if (MemLimitKB > 0)
	{
		const int32 UsedKB = lua_gc(L, LUA_GCCOUNT, 0);
		if (UsedKB > MemLimitKB)
		{
			luaL_error(L, "memory budget exceeded (%d KB used, limit %d KB)", UsedKB, MemLimitKB);
		}
	}
}

bool UUWLuaState::ExecuteLuaString(const FString& Code, FString& OutError)
{
	lua_State* InternalL = GetInternalLuaState();
	if (!InternalL)
	{
		OutError = TEXT("Lua state not initialized");
		OnExecutionResult.Broadcast(false, OutError);
		return false;
	}

	// Install preemptive instruction / timeout / memory hook whenever any quota is enabled.
	const bool bUseHook = (MaxExecutionTime > 0.0f) || (MaxInstructionsPerExecution > 0) || (MaxMemoryKB > 0);
	if (bUseHook)
	{
		const double Deadline = (MaxExecutionTime > 0.0f)
			? (FPlatformTime::Seconds() + static_cast<double>(MaxExecutionTime))
			: 0.0;
		lua_pushstring(InternalL, UW_DEADLINE_REGISTRY_KEY);
		lua_pushnumber(InternalL, Deadline);
		lua_settable(InternalL, LUA_REGISTRYINDEX);

		lua_pushstring(InternalL, UW_INSTR_COUNT_REGISTRY_KEY);
		lua_pushinteger(InternalL, 0);
		lua_settable(InternalL, LUA_REGISTRYINDEX);

		lua_pushstring(InternalL, UW_INSTR_LIMIT_REGISTRY_KEY);
		lua_pushinteger(InternalL, MaxInstructionsPerExecution);
		lua_settable(InternalL, LUA_REGISTRYINDEX);

		lua_pushstring(InternalL, UW_MEM_LIMIT_REGISTRY_KEY);
		lua_pushinteger(InternalL, MaxMemoryKB);
		lua_settable(InternalL, LUA_REGISTRYINDEX);

		lua_sethook(InternalL, UWLuaTimeoutHook, LUA_MASKCOUNT, UW_LUA_HOOK_STEP);
	}

	// Reset per-execution rate limiters
	SpawnsThisExecution = 0;

	int Result = luaL_dostring(InternalL, TCHAR_TO_UTF8(*Code));

	// Remove hook
	if (bUseHook)
	{
		lua_sethook(InternalL, nullptr, 0, 0);
	}

	if (Result != LUA_OK)
	{
		const char* Error = lua_tostring(InternalL, -1);
		OutError = FString(UTF8_TO_TCHAR(Error));
		lua_pop(InternalL, 1);
		UE_LOG(LogUWLua, Error, TEXT("[Lua Error] %s"), *OutError);
		OnExecutionResult.Broadcast(false, OutError);
		return false;
	}

	OutError.Empty();
	OnExecutionResult.Broadcast(true, TEXT("OK"));
	return true;
}

void UUWLuaState::RegisterUWAPI(lua_State* InL)
{
	// Store 'this' in registry
	lua_pushlightuserdata(InL, (void*)UW_STATE_REGISTRY_KEY);
	lua_pushlightuserdata(InL, this);
	lua_settable(InL, LUA_REGISTRYINDEX);

	lua_newtable(InL);

	static const luaL_Reg UWFunctions[] = {
		// World manipulation
		{"spawn", Lua_Spawn},
		{"destroy", Lua_Destroy},
		{"move", Lua_Move},
		{"rotate", Lua_Rotate},
		{"scale", Lua_Scale},
		{"set_property", Lua_SetProperty},
		{"get_property", Lua_GetProperty},
		// Signals
		{"connect", Lua_Connect},
		{"disconnect", Lua_Disconnect},
		{"signal", Lua_Signal},
		// Queries
		{"get_actors", Lua_GetActors},
		{"get_actors_in_radius", Lua_GetActorsInRadius},
		{"find_actor", Lua_FindActor},
		{"get_actor_class", Lua_GetActorClass},
		{"get_location", Lua_GetLocation},
		{"get_rotation", Lua_GetRotation},
		// Game state
		{"get_player_count", Lua_GetPlayerCount},
		{"get_variable", Lua_GetVariable},
		{"set_variable", Lua_SetVariable},
		{"get_time", Lua_GetTime},
		{"set_game_mode", Lua_SetGameMode},
		// Context
		{"get_camera_location", Lua_GetCameraLocation},
		{"get_camera_rotation", Lua_GetCameraRotation},
		// Undo/redo
		{"undo", Lua_Undo},
		{"redo", Lua_Redo},
		// Progress
		{"progress", Lua_Progress},
		// Debug
		{"log", Lua_Log},
		{"warn", Lua_Warn},
		{"seed", Lua_Seed},
		{"random", Lua_Random},
		// Asset discovery
		{"get_spawnable_classes", Lua_GetSpawnableClasses},
		{"get_class_properties", Lua_GetClassProperties},
		{"find_assets", Lua_FindAssets},
		{nullptr, nullptr}
	};

	luaL_setfuncs(InL, UWFunctions, 0);

	// Plugins add their own sub-tables here, while `uw` is still on the stack and before it
	// becomes reachable from script.
	RegisterLuaExtensions(InL);

	lua_setglobal(InL, "uw");

	UE_LOG(LogUWLua, Log, TEXT("UWLuaState: registered fresh 'uw' API table (33 fns + %d extensions)"),
		FUWLuaExtensionRegistry::Get().Num());
}

void UUWLuaState::RegisterLuaExtensions(lua_State* InL)
{
	// The `uw` table is at the top of the stack; everything below leaves it there.
	for (IUWLuaExtension* Extension : FUWLuaExtensionRegistry::Get())
	{
		if (Extension == nullptr)
		{
			continue;
		}

		const FString TableName = Extension->GetTableName();
		const FTCHARToUTF8 TableNameUtf8(*TableName);

		// A core uw function of the same name would be shadowed, and a script calling it
		// would get a table where it expected a function. Refuse and say so.
		lua_getfield(InL, -1, TableNameUtf8.Get());
		const bool bTaken = !lua_isnil(InL, -1);
		lua_pop(InL, 1);

		if (bTaken)
		{
			UE_LOG(LogUWLua, Warning,
				TEXT("Lua extension table 'uw.%s' collides with an existing uw entry; skipped."),
				*TableName);
			continue;
		}

		const TArray<FString> FunctionNames = Extension->GetFunctionNames();

		lua_newtable(InL);
		for (const FString& FunctionName : FunctionNames)
		{
			if (FunctionName.IsEmpty())
			{
				continue;
			}

			const FTCHARToUTF8 FunctionNameUtf8(*FunctionName);

			lua_pushlightuserdata(InL, Extension);
			lua_pushstring(InL, FunctionNameUtf8.Get());
			lua_pushcclosure(InL, &UUWLuaState::Lua_ExtensionThunk, 2);
			lua_setfield(InL, -2, FunctionNameUtf8.Get());
		}
		lua_setfield(InL, -2, TableNameUtf8.Get());

		UE_LOG(LogUWLua, Verbose, TEXT("UWLuaState: bound uw.%s with %d functions."),
			*TableName, FunctionNames.Num());
	}
}

int UUWLuaState::Lua_ExtensionThunk(lua_State* L)
{
	IUWLuaExtension* Extension =
		static_cast<IUWLuaExtension*>(lua_touserdata(L, lua_upvalueindex(1)));
	const char* FunctionName = lua_tostring(L, lua_upvalueindex(2));

	// A state built before an extension was unregistered still holds the pointer in its
	// closures. Checking the registry turns a dangling call into a script-level error.
	if (!FunctionName || !FUWLuaExtensionRegistry::Contains(Extension))
	{
		lua_pushnil(L);
		lua_pushstring(L, "this uw extension is no longer registered");
		return 2;
	}

	TArray<FString> Args;
	const int32 ArgCount = lua_gettop(L);
	Args.Reserve(ArgCount);

	for (int32 Index = 1; Index <= ArgCount; ++Index)
	{
		switch (lua_type(L, Index))
		{
		case LUA_TNIL:
			Args.Add(FString());
			break;

		case LUA_TBOOLEAN:
			Args.Add(lua_toboolean(L, Index) ? TEXT("true") : TEXT("false"));
			break;

		case LUA_TNUMBER:
		case LUA_TSTRING:
		{
			// lua_tolstring on a number converts IN PLACE, which would corrupt the stack
			// for a later pass; the value is copied out immediately, so it is safe here.
			size_t Length = 0;
			const char* Text = lua_tolstring(L, Index, &Length);
			Args.Add(FString(UTF8_TO_TCHAR(Text ? Text : "")));
			break;
		}

		default:
			lua_pushnil(L);
			lua_pushstring(L, TCHAR_TO_UTF8(*FString::Printf(
				TEXT("uw extension argument %d is a %s; only strings, numbers, booleans and nil cross this seam"),
				Index, UTF8_TO_TCHAR(lua_typename(L, lua_type(L, Index))))));
			return 2;
		}
	}

	FString Result;
	const bool bOk = Extension->CallFunction(
		FString(UTF8_TO_TCHAR(FunctionName)), Args, Result);

	if (bOk)
	{
		lua_pushstring(L, TCHAR_TO_UTF8(*Result));
		return 1;
	}

	lua_pushnil(L);
	lua_pushstring(L, TCHAR_TO_UTF8(*Result));
	return 2;
}

void UUWLuaState::ApplySandbox(lua_State* InL)
{
	if (!InL)
	{
		return;
	}

	// (Re)build the 'uw' table from fresh C++ bindings. Done first so that even if a
	// prior script replaced the global table wholesale, we overwrite it here.
	RegisterUWAPI(InL);

	// =====================================================================
	// SECURITY HARDENING — sandbox escape closures
	// =====================================================================
	// 1. Forbid any global that loads code from a string or file.
	//    Even with bLoadString = true (we still want string.* methods),
	//    the *global* loaders must be removed: load, loadstring, dofile,
	//    loadfile, require, package, module.
	//    (On the reset path these were just re-introduced by reloading the
	//    'package'/base libs, so re-nilling them here is mandatory.)
	// 2. Strip string.dump — without dump there is no way to convert
	//    Lua chunks back to bytecode and feed them to load().
	static const char* kForbiddenGlobals[] = {
		"load", "loadstring", "dofile", "loadfile",
		"require", "package", "module"
	};
	for (const char* Name : kForbiddenGlobals)
	{
		lua_pushnil(InL);
		lua_setglobal(InL, Name);
	}

	// string.dump = nil
	lua_getglobal(InL, "string");
	if (lua_istable(InL, -1))
	{
		lua_pushnil(InL);
		lua_setfield(InL, -2, "dump");
	}
	lua_pop(InL, 1);

	UE_LOG(LogUWLua, Log, TEXT("UWLuaState: sealed sandbox (forbidden globals nilled, string.dump stripped)"));
}

void UUWLuaState::ReloadConfiguredLibs(lua_State* InL)
{
	if (!InL)
	{
		return;
	}

	// Rebuild each enabled standard library from scratch.
	//
	// luaL_requiref(name, openf, glb=1) consults package.loaded[name]: if a cached
	// module table is present it REUSES it (so an in-place mutation such as
	// `string.format = nil` would survive); only on a cache miss does it run openf to
	// build a fresh table. To guarantee a genuinely clean stdlib we therefore first
	// evict each module from package.loaded, forcing luaL_requiref to invoke the
	// luaopen_* and allocate pristine tables. With glb=1 the fresh table is then
	// (re)assigned to the matching global, also undoing a wholesale global reassignment
	// (e.g. `string = {}`) and restoring clobbered base globals (pairs/print/pcall...).
	//
	// This mirrors ULuaState::LuaStateInit's lib-loading set exactly so init and reset
	// stay in lockstep. luaL_requiref leaves the module table on the stack; pop it.
	//
	// NOTE: 'package' must be (re)loaded for luaL_requiref to operate (it relies on
	// package.loaded). ApplySandbox subsequently nils the 'package' GLOBAL, but the
	// package.loaded registry table itself remains intact for the rest of this reset.
	auto EvictLoaded = [InL](const char* Name)
	{
		// package.loaded[Name] = nil  (package.loaded lives in the loaded-modules registry)
		if (lua_getfield(InL, LUA_REGISTRYINDEX, LUA_LOADED_TABLE) == LUA_TTABLE)
		{
			lua_pushnil(InL);
			lua_setfield(InL, -2, Name);
		}
		lua_pop(InL, 1); // pop the loaded table (or whatever getfield pushed)
	};

	auto RequireLib = [InL, &EvictLoaded](const char* Name, lua_CFunction OpenFn)
	{
		EvictLoaded(Name);
		luaL_requiref(InL, Name, OpenFn, 1);
		lua_pop(InL, 1);
	};

	RequireLib("package", luaopen_package);

	if (LuaLibsLoader.bLoadBase)      { RequireLib("_G", luaopen_base); }
	if (LuaLibsLoader.bLoadCoroutine) { RequireLib("coroutine", luaopen_coroutine); }
	if (LuaLibsLoader.bLoadTable)     { RequireLib("table", luaopen_table); }
	if (LuaLibsLoader.bLoadIO)        { RequireLib("io", luaopen_io); }       // disabled by ctor; guarded for completeness
	if (LuaLibsLoader.bLoadOS)        { RequireLib("os", luaopen_os); }       // disabled by ctor; guarded for completeness
	if (LuaLibsLoader.bLoadString)    { RequireLib("string", luaopen_string); }
	if (LuaLibsLoader.bLoadMath)      { RequireLib("math", luaopen_math); }
	if (LuaLibsLoader.bLoadUTF8)      { RequireLib("utf8", luaopen_utf8); }
	if (LuaLibsLoader.bLoadDebug)     { RequireLib("debug", luaopen_debug); } // disabled by ctor; guarded for completeness
}

void UUWLuaState::ResetGlobals()
{
	lua_State* InternalL = GetInternalLuaState();
	if (!InternalL)
	{
		UE_LOG(LogUWLua, Warning, TEXT("UWLuaState::ResetGlobals called before the VM was initialized — ignoring"));
		return;
	}

	const int TopBefore = lua_gettop(InternalL);

	// 1. Restore the standard-library surface (base globals + stdlib tables).
	ReloadConfiguredLibs(InternalL);

	// 2. Re-seal the sandbox: rebuild 'uw' and re-strip the loaders / string.dump that
	//    step 1 just re-introduced.
	ApplySandbox(InternalL);

	// Defensive: ensure we left the Lua stack balanced.
	lua_settop(InternalL, TopBefore);

	UE_LOG(LogUWLua, Verbose, TEXT("UWLuaState::ResetGlobals: global environment restored to clean sandbox"));
}

UUWLuaState* UUWLuaState::GetUWState(lua_State* L)
{
	lua_pushlightuserdata(L, (void*)UW_STATE_REGISTRY_KEY);
	lua_gettable(L, LUA_REGISTRYINDEX);
	UUWLuaState* State = static_cast<UUWLuaState*>(lua_touserdata(L, -1));
	lua_pop(L, 1);
	return State;
}

// ============================================================
// WORLD MANIPULATION
// ============================================================

int UUWLuaState::Lua_Spawn(lua_State* L)
{
	// Rate limit: prevent tight-loop spawning from crashing the server.
	// We check both the per-execution cap (legacy) AND the per-second token bucket
	// so a malicious script can't reset by repeatedly calling ExecuteLuaString.
	UUWLuaState* Self = GetUWState(L);
	if (Self && Self->SpawnsThisExecution >= Self->MaxSpawnsPerExecution)
	{
		return luaL_error(L, "spawn limit reached (%d actors per execution)", Self->MaxSpawnsPerExecution);
	}
	if (Self && !Self->TryConsumeSpawnBudget())
	{
		return luaL_error(L, "spawn rate limit reached (%d actors per second)", Self->MaxSpawnsPerSecond);
	}

	const char* ClassPath = luaL_checkstring(L, 1);
	float X = static_cast<float>(luaL_checknumber(L, 2));
	float Y = static_cast<float>(luaL_checknumber(L, 3));
	float Z = static_cast<float>(luaL_checknumber(L, 4));

	// SECURITY: enforce the spawn-class allowlist *before* resolving the class,
	// so a malicious script cannot trigger an async asset load on an arbitrary
	// path under /Game/... and side-channel data via the loader.
	const FString ClassPathStr(ClassPath);
	if (!UWClassAllowlist::MatchesPrefix(ClassPathStr,
			UWClassAllowlist::AllowedSpawnPrefixes,
			UE_ARRAY_COUNT(UWClassAllowlist::AllowedSpawnPrefixes)))
	{
		// Permit classes that explicitly opt-in by implementing IUWScriptableTarget,
		// but resolve them with a synchronous LoadClass first (cheap if already cached).
		UClass* Resolved = LoadClass<AActor>(nullptr, *ClassPathStr);
		if (!UWClassAllowlist::IsSpawnAllowed(ClassPathStr, Resolved))
		{
			return luaL_error(L, "spawn rejected: class '%s' is not on the script allowlist",
				TCHAR_TO_UTF8(*ClassPathStr));
		}
	}

	GET_SCRIPTING(Scripting);
	AActor* Spawned = Scripting->SpawnPrimitive(ClassPathStr, FVector(X, Y, Z));
	if (Spawned)
	{
		if (Self) Self->SpawnsThisExecution++;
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
	GET_SCRIPTING(Scripting);
	lua_pushboolean(L, Scripting->DestroyActorByID(FString(luaL_checkstring(L, 1))));
	return 1;
}

int UUWLuaState::Lua_Move(lua_State* L)
{
	const char* ID = luaL_checkstring(L, 1);
	float X = static_cast<float>(luaL_checknumber(L, 2));
	float Y = static_cast<float>(luaL_checknumber(L, 3));
	float Z = static_cast<float>(luaL_checknumber(L, 4));
	GET_SCRIPTING(Scripting);
	lua_pushboolean(L, Scripting->SetActorLocation(FString(ID), FVector(X, Y, Z)));
	return 1;
}

int UUWLuaState::Lua_Rotate(lua_State* L)
{
	const char* ID = luaL_checkstring(L, 1);
	float Pitch = static_cast<float>(luaL_checknumber(L, 2));
	float Yaw = static_cast<float>(luaL_checknumber(L, 3));
	float Roll = static_cast<float>(luaL_checknumber(L, 4));
	GET_SCRIPTING(Scripting);
	lua_pushboolean(L, Scripting->SetActorRotation(FString(ID), FRotator(Pitch, Yaw, Roll)));
	return 1;
}

int UUWLuaState::Lua_Scale(lua_State* L)
{
	const char* ID = luaL_checkstring(L, 1);
	float SX = static_cast<float>(luaL_checknumber(L, 2));
	float SY = static_cast<float>(luaL_checknumber(L, 3));
	float SZ = static_cast<float>(luaL_checknumber(L, 4));
	GET_SCRIPTING(Scripting);
	lua_pushboolean(L, Scripting->SetActorScale(FString(ID), FVector(SX, SY, SZ)));
	return 1;
}

int UUWLuaState::Lua_SetProperty(lua_State* L)
{
	const char* ID = luaL_checkstring(L, 1);
	const char* PropName = luaL_checkstring(L, 2);
	const char* Value = luaL_checkstring(L, 3);
	GET_SCRIPTING(Scripting);
	lua_pushboolean(L, Scripting->SetActorProperty(FString(ID), FName(PropName), FString(Value)));
	return 1;
}

int UUWLuaState::Lua_GetProperty(lua_State* L)
{
	const char* ID = luaL_checkstring(L, 1);
	const char* PropName = luaL_checkstring(L, 2);
	GET_SCRIPTING(Scripting);
	FString Value = Scripting->GetActorProperty(FString(ID), FName(PropName));
	lua_pushstring(L, TCHAR_TO_UTF8(*Value));
	return 1;
}

// ============================================================
// SIGNALS
// ============================================================

int UUWLuaState::Lua_Connect(lua_State* L)
{
	GET_SCRIPTING(Scripting);
	lua_pushboolean(L, Scripting->ConnectPrimitives(FString(luaL_checkstring(L, 1)), FString(luaL_checkstring(L, 2))));
	return 1;
}

int UUWLuaState::Lua_Disconnect(lua_State* L)
{
	GET_SCRIPTING(Scripting);
	lua_pushboolean(L, Scripting->DisconnectPrimitives(FString(luaL_checkstring(L, 1)), FString(luaL_checkstring(L, 2))));
	return 1;
}

int UUWLuaState::Lua_Signal(lua_State* L)
{
	const char* TargetID = luaL_checkstring(L, 1);
	const char* SignalName = luaL_checkstring(L, 2);
	float Value = lua_isnumber(L, 3) ? static_cast<float>(lua_tonumber(L, 3)) : 0.0f;
	GET_SCRIPTING(Scripting);
	lua_pushboolean(L, Scripting->SendSignal(FString(TargetID), FName(SignalName), Value));
	return 1;
}

// ============================================================
// QUERIES
// ============================================================

int UUWLuaState::Lua_GetActors(lua_State* L)
{
	const char* ClassFilter = lua_isstring(L, 1) ? lua_tostring(L, 1) : "";
	GET_SCRIPTING(Scripting);
	TArray<FString> IDs = Scripting->GetAllActorIDs(FString(ClassFilter));

	lua_newtable(L);
	for (int32 i = 0; i < IDs.Num(); i++)
	{
		lua_pushinteger(L, i + 1);
		lua_pushstring(L, TCHAR_TO_UTF8(*IDs[i]));
		lua_settable(L, -3);
	}
	return 1;
}

int UUWLuaState::Lua_GetActorsInRadius(lua_State* L)
{
	float X = static_cast<float>(luaL_checknumber(L, 1));
	float Y = static_cast<float>(luaL_checknumber(L, 2));
	float Z = static_cast<float>(luaL_checknumber(L, 3));
	float Radius = static_cast<float>(luaL_checknumber(L, 4));
	GET_SCRIPTING(Scripting);
	TArray<FString> IDs = Scripting->GetActorsInRadius(FVector(X, Y, Z), Radius);

	lua_newtable(L);
	for (int32 i = 0; i < IDs.Num(); i++)
	{
		lua_pushinteger(L, i + 1);
		lua_pushstring(L, TCHAR_TO_UTF8(*IDs[i]));
		lua_settable(L, -3);
	}
	return 1;
}

int UUWLuaState::Lua_FindActor(lua_State* L)
{
	GET_SCRIPTING(Scripting);
	FString Found = Scripting->FindActorByName(FString(luaL_checkstring(L, 1)));
	if (Found.IsEmpty())
		lua_pushnil(L);
	else
		lua_pushstring(L, TCHAR_TO_UTF8(*Found));
	return 1;
}

int UUWLuaState::Lua_GetActorClass(lua_State* L)
{
	GET_SCRIPTING(Scripting);
	FString ClassName = Scripting->GetActorClass(FString(luaL_checkstring(L, 1)));
	lua_pushstring(L, TCHAR_TO_UTF8(*ClassName));
	return 1;
}

int UUWLuaState::Lua_GetLocation(lua_State* L)
{
	GET_SCRIPTING(Scripting);
	FVector Loc = Scripting->GetActorLocation(FString(luaL_checkstring(L, 1)));
	lua_pushnumber(L, Loc.X);
	lua_pushnumber(L, Loc.Y);
	lua_pushnumber(L, Loc.Z);
	return 3;
}

int UUWLuaState::Lua_GetRotation(lua_State* L)
{
	GET_SCRIPTING(Scripting);
	FRotator Rot = Scripting->GetActorRotation(FString(luaL_checkstring(L, 1)));
	lua_pushnumber(L, Rot.Pitch);
	lua_pushnumber(L, Rot.Yaw);
	lua_pushnumber(L, Rot.Roll);
	return 3;
}

// ============================================================
// GAME STATE
// ============================================================

int UUWLuaState::Lua_GetPlayerCount(lua_State* L)
{
	GET_SCRIPTING(Scripting);
	lua_pushinteger(L, Scripting->GetPlayerCount());
	return 1;
}

int UUWLuaState::Lua_GetVariable(lua_State* L)
{
	const char* Key = luaL_checkstring(L, 1);
	float Default = lua_isnumber(L, 2) ? static_cast<float>(lua_tonumber(L, 2)) : 0.0f;
	GET_SCRIPTING(Scripting);
	lua_pushnumber(L, Scripting->GetGameVariable(FName(Key), Default));
	return 1;
}

int UUWLuaState::Lua_SetVariable(lua_State* L)
{
	const char* Key = luaL_checkstring(L, 1);
	float Value = static_cast<float>(luaL_checknumber(L, 2));
	UUWLuaState* State = GetUWState(L);
	if (!State || !State->GetWorld()) return 0;
	UGameInstance* GI = State->GetWorld()->GetGameInstance();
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

int UUWLuaState::Lua_SetGameMode(lua_State* L)
{
	const char* GameModePath = luaL_checkstring(L, 1);
	const FString GameModePathStr(GameModePath);

	// SECURITY: only NAL-owned game modes can be selected from script. This prevents
	// a script from forcing the next-level transition into an arbitrary GameMode
	// class (which could be a project-internal mode with relaxed cheat checks).
	if (!UWClassAllowlist::IsGameModeAllowed(GameModePathStr))
	{
		return luaL_error(L, "set_game_mode rejected: '%s' is not on the allowlist",
			TCHAR_TO_UTF8(*GameModePathStr));
	}

	GET_SCRIPTING(Scripting);
	lua_pushboolean(L, Scripting->SetGameMode(GameModePathStr));
	return 1;
}

// ============================================================
// CONTEXT
// ============================================================

int UUWLuaState::Lua_GetCameraLocation(lua_State* L)
{
	GET_SCRIPTING(Scripting);
	FVector Loc = Scripting->GetCameraLocation();
	lua_pushnumber(L, Loc.X);
	lua_pushnumber(L, Loc.Y);
	lua_pushnumber(L, Loc.Z);
	return 3;
}

int UUWLuaState::Lua_GetCameraRotation(lua_State* L)
{
	GET_SCRIPTING(Scripting);
	FRotator Rot = Scripting->GetCameraRotation();
	lua_pushnumber(L, Rot.Pitch);
	lua_pushnumber(L, Rot.Yaw);
	lua_pushnumber(L, Rot.Roll);
	return 3;
}

// ============================================================
// UNDO / REDO
// ============================================================

int UUWLuaState::Lua_Undo(lua_State* L)
{
	GET_SCRIPTING(Scripting);
	lua_pushboolean(L, Scripting->Undo());
	return 1;
}

int UUWLuaState::Lua_Redo(lua_State* L)
{
	GET_SCRIPTING(Scripting);
	lua_pushboolean(L, Scripting->Redo());
	return 1;
}

// ============================================================
// PROGRESS
// ============================================================

int UUWLuaState::Lua_Progress(lua_State* L)
{
	const char* Message = luaL_checkstring(L, 1);
	UUWLuaState* State = GetUWState(L);
	if (!State || !State->GetWorld()) return 0;
	UGameInstance* GI = State->GetWorld()->GetGameInstance();
	UUWScriptingSubsystem* Scripting = GI ? GI->GetSubsystem<UUWScriptingSubsystem>() : nullptr;
	if (Scripting) Scripting->ReportProgress(FString(UTF8_TO_TCHAR(Message)));
	UE_LOG(LogUWLua, Log, TEXT("[Progress] %s"), UTF8_TO_TCHAR(Message));
	return 0;
}

// ============================================================
// DEBUG
// ============================================================

int UUWLuaState::Lua_Log(lua_State* L)
{
	UE_LOG(LogUWLua, Log, TEXT("[Lua] %s"), UTF8_TO_TCHAR(luaL_checkstring(L, 1)));
	return 0;
}

int UUWLuaState::Lua_Warn(lua_State* L)
{
	UE_LOG(LogUWLua, Warning, TEXT("[Lua] %s"), UTF8_TO_TCHAR(luaL_checkstring(L, 1)));
	return 0;
}

int UUWLuaState::Lua_Seed(lua_State* L)
{
	const int32 SeedValue = static_cast<int32>(luaL_checkinteger(L, 1));
	if (UUWLuaState* State = GetUWState(L))
	{
		State->SetRandomSeed(SeedValue);
	}
	return 0;
}

int UUWLuaState::Lua_Random(lua_State* L)
{
	const float Min = static_cast<float>(luaL_checknumber(L, 1));
	const float Max = static_cast<float>(luaL_checknumber(L, 2));
	if (UUWLuaState* State = GetUWState(L))
	{
		lua_pushnumber(L, State->DeterministicRng.FRandRange(Min, Max));
	}
	else
	{
		lua_pushnumber(L, FMath::RandRange(Min, Max));
	}
	return 1;
}

// ============================================================
// ASSET DISCOVERY
// ============================================================

int UUWLuaState::Lua_GetSpawnableClasses(lua_State* L)
{
	GET_SCRIPTING(Scripting);
	TArray<FString> Classes = Scripting->GetSpawnableClasses();

	lua_newtable(L);
	for (int32 i = 0; i < Classes.Num(); i++)
	{
		lua_pushinteger(L, i + 1);
		lua_pushstring(L, TCHAR_TO_UTF8(*Classes[i]));
		lua_settable(L, -3);
	}
	return 1;
}

int UUWLuaState::Lua_GetClassProperties(lua_State* L)
{
	const char* ClassPath = luaL_checkstring(L, 1);
	GET_SCRIPTING(Scripting);
	TMap<FString, FString> Props = Scripting->GetClassProperties(FString(ClassPath));

	lua_newtable(L);
	for (const auto& Pair : Props)
	{
		lua_pushstring(L, TCHAR_TO_UTF8(*Pair.Key));
		lua_pushstring(L, TCHAR_TO_UTF8(*Pair.Value));
		lua_settable(L, -3);
	}
	return 1;
}

int UUWLuaState::Lua_FindAssets(lua_State* L)
{
	const char* Query = luaL_checkstring(L, 1);
	int32 MaxResults = lua_isnumber(L, 2) ? static_cast<int32>(lua_tointeger(L, 2)) : 20;
	GET_SCRIPTING(Scripting);
	TArray<FString> Assets = Scripting->FindAssets(FString(Query), MaxResults);

	lua_newtable(L);
	for (int32 i = 0; i < Assets.Num(); i++)
	{
		lua_pushinteger(L, i + 1);
		lua_pushstring(L, TCHAR_TO_UTF8(*Assets[i]));
		lua_settable(L, -3);
	}
	return 1;
}
