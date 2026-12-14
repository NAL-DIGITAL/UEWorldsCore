// Copyright NALWorlds Team. All Rights Reserved.
//
// The uw.* Lua extension seam: IUWLuaExtension + FUWLuaExtensionRegistry + the thunk that
// binds them into the sandboxed `uw` table.
//
// These are also the first automated tests of UWLuaState at all - the 33 core uw.*
// functions have never had any - so the end-to-end cases here deliberately go through
// ExecuteLuaString and a real lua_State rather than calling the seam in C++. What is being
// checked is not "the interface compiles" but "a script can call it, gets the values back,
// and cannot reach anything that was not offered".
//
// The recording extension below is how a script's side of the call is observed without
// touching the Lua stack from the test: a script that wants to prove what it received
// simply passes it back in.

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "Core/IUWLuaExtension.h"
#include "Core/UWLuaExtensionRegistry.h"
#include "Core/UWLuaContextProvider.h"
#include "Core/UWLuaState.h"
#include "Engine/GameInstance.h"
#include "UObject/StrongObjectPtr.h"

namespace UWLuaExtensionTestHelpers
{
	/** Records every call it receives, and answers in the three ways the seam allows. */
	class FRecordingLuaExtension : public IUWLuaExtension
	{
	public:
		explicit FRecordingLuaExtension(const FString& InTableName)
			: TableName(InTableName)
		{
		}

		virtual FString GetTableName() const override { return TableName; }

		virtual TArray<FString> GetFunctionNames() const override
		{
			return { TEXT("echo"), TEXT("remember"), TEXT("fail") };
		}

		virtual bool CallFunction(const FString& FunctionName, const TArray<FString>& Args,
		                          FString& OutResult) const override
		{
			Calls.Add({ FunctionName, Args });

			if (FunctionName == TEXT("fail"))
			{
				OutResult = TEXT("deliberate failure");
				return false;
			}

			OutResult = FString::Join(Args, TEXT("|"));
			return true;
		}

		struct FCall
		{
			FString Function;
			TArray<FString> Args;
		};

		/** Mutable: CallFunction is const because the seam promises the extension is a
		 *  service and not a thing scripts can rebuild, not because it cannot observe. */
		mutable TArray<FCall> Calls;
		FString TableName;
	};

	/** Registers on construction and always unregisters, including when a test returns
	 *  early on a failed assertion - a leaked registration would change what every later
	 *  test in the process sees in its `uw` table. */
	struct FScopedRegistration
	{
		explicit FScopedRegistration(IUWLuaExtension* InExtension)
			: Extension(InExtension)
		{
			bRegistered = FUWLuaExtensionRegistry::Register(Extension);
		}

		~FScopedRegistration()
		{
			FUWLuaExtensionRegistry::Unregister(Extension);
		}

		IUWLuaExtension* Extension = nullptr;
		bool bRegistered = false;
	};

	/** A fresh state per test.
	 *
	 *  GetLuaState() is what actually creates the lua_State and runs LuaStateInit, and so
	 *  it is also the moment the `uw` table is built from whatever the registry holds -
	 *  every extension a test wants to see must be registered BEFORE this call. A null
	 *  world is fine: LuaMachine only stores it, and nothing on this path needs one. */
	static TStrongObjectPtr<UUWLuaState> MakeState()
	{
		TStrongObjectPtr<UUWLuaState> State(NewObject<UUWLuaState>(GetTransientPackage()));
		State->GetLuaState(nullptr);
		return State;
	}
}

// =====================================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWLuaExtensionNameRulesTest,
	"UEWorlds.Lua.Extensions.NameRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUWLuaExtensionNameRulesTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("a plain word"), FUWLuaExtensionRegistry::IsValidTableName(TEXT("life")));
	TestTrue(TEXT("an underscore start"), FUWLuaExtensionRegistry::IsValidTableName(TEXT("_life")));
	TestTrue(TEXT("digits after the first character"),
		FUWLuaExtensionRegistry::IsValidTableName(TEXT("life2_b")));

	TestFalse(TEXT("empty"), FUWLuaExtensionRegistry::IsValidTableName(FString()));
	TestFalse(TEXT("leading digit"), FUWLuaExtensionRegistry::IsValidTableName(TEXT("2life")));
	TestFalse(TEXT("a dot - uw.a.b.c is not a table this can create"),
		FUWLuaExtensionRegistry::IsValidTableName(TEXT("a.b")));
	TestFalse(TEXT("a space"), FUWLuaExtensionRegistry::IsValidTableName(TEXT("my life")));
	TestFalse(TEXT("a dash"), FUWLuaExtensionRegistry::IsValidTableName(TEXT("my-life")));

	return true;
}

// =====================================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWLuaExtensionRegistryTest,
	"UEWorlds.Lua.Extensions.Registry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUWLuaExtensionRegistryTest::RunTest(const FString& Parameters)
{
	using namespace UWLuaExtensionTestHelpers;

	AddExpectedMessagePlain(TEXT("A null Lua extension was not registered"), ELogVerbosity::Warning,
		EAutomationExpectedMessageFlags::Contains, 0);
	AddExpectedMessagePlain(TEXT("is not a plain identifier"), ELogVerbosity::Warning,
		EAutomationExpectedMessageFlags::Contains, 0);
	AddExpectedMessagePlain(TEXT("is already registered"), ELogVerbosity::Warning,
		EAutomationExpectedMessageFlags::Contains, 0);
	AddExpectedMessagePlain(TEXT("is already claimed by another extension"), ELogVerbosity::Warning,
		EAutomationExpectedMessageFlags::Contains, 0);

	TestFalse(TEXT("a null extension is refused"), FUWLuaExtensionRegistry::Register(nullptr));
	TestFalse(TEXT("Contains(nullptr) is false, not a crash"),
		FUWLuaExtensionRegistry::Contains(nullptr));

	FRecordingLuaExtension Badly(TEXT("not a name"));
	TestFalse(TEXT("a table name that is not an identifier is refused"),
		FUWLuaExtensionRegistry::Register(&Badly));
	TestFalse(TEXT("and it is not in the registry"), FUWLuaExtensionRegistry::Contains(&Badly));

	FRecordingLuaExtension First(TEXT("uwtest_first"));
	FRecordingLuaExtension Second(TEXT("uwtest_second"));
	FRecordingLuaExtension Impostor(TEXT("uwtest_first"));

	const int32 Before = FUWLuaExtensionRegistry::Get().Num();
	{
		FScopedRegistration FirstScope(&First);
		FScopedRegistration SecondScope(&Second);

		TestTrue(TEXT("the first registers"), FirstScope.bRegistered);
		TestTrue(TEXT("the second registers"), SecondScope.bRegistered);
		TestTrue(TEXT("the first is there"), FUWLuaExtensionRegistry::Contains(&First));
		TestTrue(TEXT("the second is there"), FUWLuaExtensionRegistry::Contains(&Second));
		TestEqual(TEXT("two more than before"), FUWLuaExtensionRegistry::Get().Num(), Before + 2);

		// Registration order is the order the tables get built in, so it is part of the
		// contract rather than an accident of the container.
		const TArray<IUWLuaExtension*> All = FUWLuaExtensionRegistry::Get();
		TestTrue(TEXT("the first comes before the second"),
			All.IndexOfByKey(static_cast<IUWLuaExtension*>(&First)) <
			All.IndexOfByKey(static_cast<IUWLuaExtension*>(&Second)));

		TestFalse(TEXT("the same extension twice is refused"),
			FUWLuaExtensionRegistry::Register(&First));
		TestEqual(TEXT("and did not grow the registry"),
			FUWLuaExtensionRegistry::Get().Num(), Before + 2);

		TestFalse(TEXT("a second owner of one table name is refused"),
			FUWLuaExtensionRegistry::Register(&Impostor));
		TestFalse(TEXT("and the impostor is not registered"),
			FUWLuaExtensionRegistry::Contains(&Impostor));
		TestTrue(TEXT("the original still is"), FUWLuaExtensionRegistry::Contains(&First));
	}

	TestEqual(TEXT("both scopes unregistered"), FUWLuaExtensionRegistry::Get().Num(), Before);
	TestFalse(TEXT("the first is gone"), FUWLuaExtensionRegistry::Contains(&First));

	// Unregistering something that was never in is a no-op, not a problem.
	FUWLuaExtensionRegistry::Unregister(&Impostor);
	FUWLuaExtensionRegistry::Unregister(nullptr);
	TestEqual(TEXT("still unchanged"), FUWLuaExtensionRegistry::Get().Num(), Before);

	return true;
}

// =====================================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWLuaExtensionCallsFromLuaTest,
	"UEWorlds.Lua.Extensions.CallsFromLua",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUWLuaExtensionCallsFromLuaTest::RunTest(const FString& Parameters)
{
	using namespace UWLuaExtensionTestHelpers;

	FRecordingLuaExtension Extension(TEXT("uwtest"));
	FScopedRegistration Scope(&Extension);
	if (!TestTrue(TEXT("the extension registered"), Scope.bRegistered)) { return false; }

	TStrongObjectPtr<UUWLuaState> State = MakeState();

	FString Error;
	const bool bRan = State->ExecuteLuaString(
		TEXT("uw.uwtest.echo('a', 2, true, nil)"), Error);

	if (!TestTrue(FString::Printf(TEXT("the script ran: %s"), *Error), bRan)) { return false; }

	if (!TestEqual(TEXT("exactly one call arrived"), Extension.Calls.Num(), 1)) { return false; }
	TestEqual(TEXT("under the name it was bound as"), Extension.Calls[0].Function, FString(TEXT("echo")));

	// Every Lua type the seam accepts, in order. A number arrives in its Lua string form,
	// a boolean as true/false, nil as empty - documented on IUWLuaExtension::CallFunction.
	const TArray<FString>& Args = Extension.Calls[0].Args;
	if (!TestEqual(TEXT("four arguments"), Args.Num(), 4)) { return false; }
	TestEqual(TEXT("a string"), Args[0], FString(TEXT("a")));
	TestEqual(TEXT("a number"), Args[1], FString(TEXT("2")));
	TestEqual(TEXT("a boolean"), Args[2], FString(TEXT("true")));
	TestEqual(TEXT("nil"), Args[3], FString());

	return true;
}

// =====================================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWLuaExtensionReturnsToLuaTest,
	"UEWorlds.Lua.Extensions.ReturnsToLua",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUWLuaExtensionReturnsToLuaTest::RunTest(const FString& Parameters)
{
	using namespace UWLuaExtensionTestHelpers;

	FRecordingLuaExtension Extension(TEXT("uwtest"));
	FScopedRegistration Scope(&Extension);
	if (!TestTrue(TEXT("the extension registered"), Scope.bRegistered)) { return false; }

	TStrongObjectPtr<UUWLuaState> State = MakeState();

	// The script feeds what it received straight back in, so the value that crossed into
	// Lua is observable without the test touching the Lua stack.
	FString Error;
	const bool bRan = State->ExecuteLuaString(
		TEXT("uw.uwtest.remember(uw.uwtest.echo('x', 'y'))"), Error);

	if (!TestTrue(FString::Printf(TEXT("the script ran: %s"), *Error), bRan)) { return false; }

	if (!TestEqual(TEXT("echo then remember"), Extension.Calls.Num(), 2)) { return false; }
	TestEqual(TEXT("the inner call"), Extension.Calls[0].Function, FString(TEXT("echo")));
	TestEqual(TEXT("the outer call"), Extension.Calls[1].Function, FString(TEXT("remember")));

	// One return value on success, and it is what CallFunction wrote.
	if (!TestEqual(TEXT("a successful call returns exactly one value"),
		Extension.Calls[1].Args.Num(), 1)) { return false; }
	TestEqual(TEXT("and it made the whole round trip"),
		Extension.Calls[1].Args[0], FString(TEXT("x|y")));

	return true;
}

// =====================================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWLuaExtensionFailureTest,
	"UEWorlds.Lua.Extensions.FailureIsNilPlusMessage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUWLuaExtensionFailureTest::RunTest(const FString& Parameters)
{
	using namespace UWLuaExtensionTestHelpers;

	FRecordingLuaExtension Extension(TEXT("uwtest"));
	FScopedRegistration Scope(&Extension);
	if (!TestTrue(TEXT("the extension registered"), Scope.bRegistered)) { return false; }

	TStrongObjectPtr<UUWLuaState> State = MakeState();

	FString Error;
	const bool bRan = State->ExecuteLuaString(
		TEXT("local ok, err = uw.uwtest.fail('anything')\n")
		TEXT("uw.uwtest.remember(tostring(ok), err)"), Error);

	if (!TestTrue(FString::Printf(TEXT("the script ran: %s"), *Error), bRan)) { return false; }
	if (!TestEqual(TEXT("fail then remember"), Extension.Calls.Num(), 2)) { return false; }

	const TArray<FString>& Reported = Extension.Calls[1].Args;
	if (!TestEqual(TEXT("two values came back from the failing call"), Reported.Num(), 2))
	{
		return false;
	}

	// nil first: `assert(uw.x.y())` and `local v = uw.x.y() or default` both need this.
	TestEqual(TEXT("the first return value is nil"), Reported[0], FString(TEXT("nil")));
	TestEqual(TEXT("the second is the message the extension wrote"),
		Reported[1], FString(TEXT("deliberate failure")));

	return true;
}

// =====================================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWLuaExtensionShadowingTest,
	"UEWorlds.Lua.Extensions.CannotShadowACoreFunction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUWLuaExtensionShadowingTest::RunTest(const FString& Parameters)
{
	using namespace UWLuaExtensionTestHelpers;

	AddExpectedMessagePlain(TEXT("collides with an existing uw entry"), ELogVerbosity::Warning,
		EAutomationExpectedMessageFlags::Contains, 0);

	// "spawn" is a real uw function. The registry has no reason to refuse the name - no
	// other EXTENSION claims it - so the refusal has to happen where the table is built,
	// or uw.spawn would become a table and every script calling it would break.
	FRecordingLuaExtension Extension(TEXT("spawn"));
	FScopedRegistration Scope(&Extension);
	if (!TestTrue(TEXT("the registry accepted the name"), Scope.bRegistered)) { return false; }

	// A second, well-named extension is how the script reports what it saw.
	FRecordingLuaExtension Observer(TEXT("uwtest"));
	FScopedRegistration ObserverScope(&Observer);
	if (!TestTrue(TEXT("the observer registered"), ObserverScope.bRegistered)) { return false; }

	TStrongObjectPtr<UUWLuaState> State = MakeState();

	FString Error;
	const bool bRan = State->ExecuteLuaString(
		TEXT("uw.uwtest.remember(type(uw.spawn))"), Error);

	if (!TestTrue(FString::Printf(TEXT("the script ran: %s"), *Error), bRan)) { return false; }
	if (!TestEqual(TEXT("one report"), Observer.Calls.Num(), 1)) { return false; }
	if (!TestEqual(TEXT("one value"), Observer.Calls[0].Args.Num(), 1)) { return false; }

	TestEqual(TEXT("uw.spawn is still the core function, not the extension's table"),
		Observer.Calls[0].Args[0], FString(TEXT("function")));

	TestEqual(TEXT("and the shadowing extension was never called"), Extension.Calls.Num(), 0);

	return true;
}

// =====================================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWLuaExtensionStalePointerTest,
	"UEWorlds.Lua.Extensions.UnregisteredExtensionIsAScriptError",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUWLuaExtensionStalePointerTest::RunTest(const FString& Parameters)
{
	using namespace UWLuaExtensionTestHelpers;

	FRecordingLuaExtension Observer(TEXT("uwtest"));
	FScopedRegistration ObserverScope(&Observer);
	if (!TestTrue(TEXT("the observer registered"), ObserverScope.bRegistered)) { return false; }

	// Declared out here, built inside: the `uw` table is assembled when the state is
	// created, so the doomed extension has to be registered before that happens.
	TStrongObjectPtr<UUWLuaState> State;

	{
		FRecordingLuaExtension Doomed(TEXT("uwtest_doomed"));
		FScopedRegistration DoomedScope(&Doomed);
		if (!TestTrue(TEXT("the doomed extension registered"), DoomedScope.bRegistered))
		{
			return false;
		}

		State = MakeState();

		// The table now holds a closure carrying a pointer to Doomed.
		FString Warmup;
		if (!TestTrue(TEXT("the state binds both extensions"),
			State->ExecuteLuaString(TEXT("uw.uwtest_doomed.echo('still here')"), Warmup)))
		{
			return false;
		}
		TestEqual(TEXT("and the call arrived"), Doomed.Calls.Num(), 1);
	}
	// Doomed is unregistered here, and about to be destroyed - the closure still holds it.

	FString Error;
	const bool bRan = State->ExecuteLuaString(
		TEXT("local ok, err = uw.uwtest_doomed.echo('gone')\n")
		TEXT("uw.uwtest.remember(tostring(ok), err)"), Error);

	if (!TestTrue(FString::Printf(TEXT("the script ran rather than crashing: %s"), *Error), bRan))
	{
		return false;
	}

	if (!TestEqual(TEXT("the observer heard about it"), Observer.Calls.Num(), 1)) { return false; }
	if (!TestEqual(TEXT("two values"), Observer.Calls[0].Args.Num(), 2)) { return false; }

	TestEqual(TEXT("a call into an unregistered extension is nil"),
		Observer.Calls[0].Args[0], FString(TEXT("nil")));
	TestTrue(TEXT("with a message saying why"),
		Observer.Calls[0].Args[1].Contains(TEXT("no longer registered")));

	return true;
}

// =====================================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWLuaExtensionSurfaceIsClosedTest,
	"UEWorlds.Lua.Extensions.SurfaceIsExactlyWhatWasOffered",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUWLuaExtensionSurfaceIsClosedTest::RunTest(const FString& Parameters)
{
	using namespace UWLuaExtensionTestHelpers;

	FRecordingLuaExtension Extension(TEXT("uwtest"));
	FScopedRegistration Scope(&Extension);
	if (!TestTrue(TEXT("the extension registered"), Scope.bRegistered)) { return false; }

	TStrongObjectPtr<UUWLuaState> State = MakeState();

	FString Error;
	const bool bRan = State->ExecuteLuaString(
		TEXT("local names = {}\n")
		TEXT("for k, v in pairs(uw.uwtest) do names[#names + 1] = k .. ':' .. type(v) end\n")
		TEXT("table.sort(names)\n")
		TEXT("uw.uwtest.remember(table.concat(names, ','), type(uw.uwtest.not_offered))"), Error);

	if (!TestTrue(FString::Printf(TEXT("the script ran: %s"), *Error), bRan)) { return false; }

	// remember() is the last call; echo/fail were not called, so it is the only one.
	if (!TestEqual(TEXT("one call"), Extension.Calls.Num(), 1)) { return false; }
	if (!TestEqual(TEXT("two values"), Extension.Calls[0].Args.Num(), 2)) { return false; }

	TestEqual(TEXT("the table carries exactly the three names that were offered"),
		Extension.Calls[0].Args[0],
		FString(TEXT("echo:function,fail:function,remember:function")));

	TestEqual(TEXT("a name that was not offered is not reachable"),
		Extension.Calls[0].Args[1], FString(TEXT("nil")));

	return true;
}

// =====================================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWLuaExtensionApiReferenceTest,
	"UEWorlds.Lua.Extensions.ReachesTheAIEditorsApiReference",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUWLuaExtensionApiReferenceTest::RunTest(const FString& Parameters)
{
	using namespace UWLuaExtensionTestHelpers;

	// UWLuaContextProvider::GetAPIReference() is the whole of what an LLM session is told
	// about uw.*. An extension that works perfectly and is absent from this text is an
	// extension the AI Editor will never call, which is indistinguishable from one that
	// was never written.
	const FString Before = UUWLuaContextProvider::GetAPIReference();
	TestFalse(TEXT("the table is not there before it is registered"),
		Before.Contains(TEXT("uw.uwtest")));

	{
		FRecordingLuaExtension Extension(TEXT("uwtest"));
		FScopedRegistration Scope(&Extension);
		if (!TestTrue(TEXT("the extension registered"), Scope.bRegistered)) { return false; }

		const FString During = UUWLuaContextProvider::GetAPIReference();

		TestTrue(TEXT("the core functions are still described"),
			During.Contains(TEXT("uw.spawn(classPath")));
		TestTrue(TEXT("and the table has its own heading"),
			During.Contains(TEXT("-- uw.uwtest")));

		// The default implementation names every function, so a plugin that documents
		// nothing is still reachable.
		for (const FString& Name : Extension.GetFunctionNames())
		{
			TestTrue(FString::Printf(TEXT("%s is named"), *Name),
				During.Contains(FString::Printf(TEXT("uw.uwtest.%s"), *Name)));
		}
	}

	TestEqual(TEXT("and it is gone again once unregistered"),
		UUWLuaContextProvider::GetAPIReference(), Before);

	return true;
}

// =====================================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWLuaExtensionFullContextTest,
	"UEWorlds.Lua.Extensions.ReachesTheContextTheAIEditorActuallySends",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUWLuaExtensionFullContextTest::RunTest(const FString& Parameters)
{
	using namespace UWLuaExtensionTestHelpers;

	// One link further out than the test above. UWAIEditorSubsystem does not call
	// GetAPIReference; it calls CollectFullContext, and puts the result in the "context"
	// field of the request it posts to the LLM backend. A reference that is correct but
	// never assembled into that string is still a table the model is never told about, so
	// the assembly is what is pinned here rather than the piece.
	//
	// The provider is built outside a running game deliberately: every collector guards a
	// null world, which is what makes this checkable headlessly at all.
	UGameInstance* Outer = NewObject<UGameInstance>(GetTransientPackage());
	TStrongObjectPtr<UUWLuaContextProvider> Provider(NewObject<UUWLuaContextProvider>(Outer));

	const FString Before = Provider->CollectFullContext();
	TestTrue(TEXT("the context is assembled even with no world"), Before.Len() > 0);
	TestFalse(TEXT("and does not mention a table nobody registered"),
		Before.Contains(TEXT("uw.uwtest")));

	{
		FRecordingLuaExtension Extension(TEXT("uwtest"));
		FScopedRegistration Scope(&Extension);
		if (!TestTrue(TEXT("the extension registered"), Scope.bRegistered)) { return false; }

		const FString During = Provider->CollectFullContext();

		TestTrue(TEXT("the extension reaches the context that is actually sent"),
			During.Contains(TEXT("-- uw.uwtest")));
		TestTrue(TEXT("with its functions"), During.Contains(TEXT("uw.uwtest.echo")));

		// The world sections are still there around it - the reference is appended, not
		// substituted for the rest of what the model is told.
		TestTrue(TEXT("the context still opens with the world header"),
			During.Contains(TEXT("=== WORLD CONTEXT ===")));
		TestTrue(TEXT("and the core API is still described"),
			During.Contains(TEXT("uw.spawn(classPath")));
	}

	TestEqual(TEXT("and the context is back to what it was once unregistered"),
		Provider->CollectFullContext(), Before);

	return true;
}

#endif	// WITH_DEV_AUTOMATION_TESTS
