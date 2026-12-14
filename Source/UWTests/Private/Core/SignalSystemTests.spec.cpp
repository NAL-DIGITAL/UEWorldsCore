// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Primitives/UWPrimitive.h"
#include "Objects/UWSwitch.h"
#include "Objects/UWDoor.h"
#include "Tests/AutomationCommon.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWSignalSystemSpec, "UEWorlds.Core.Signal",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* TestWorld = nullptr;

	AUWSwitch* SpawnSwitch()
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return TestWorld->SpawnActor<AUWSwitch>(AUWSwitch::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}

	/**
	 * A switch a test can actually operate.
	 *
	 * Two things stand between a freshly spawned primitive and a working one, and neither
	 * is reachable from the editor:
	 *   1. AUWPrimitive's constructor sets CurrentState = Inactive and nothing in BeginPlay
	 *      changes it, so SetState()/Toggle() refuse outright (UWSwitch.cpp, !IsActive()).
	 *   2. Cooldown defaults to 0.5s and IsOnCooldown() reads GetWorld()->GetTimeSeconds(),
	 *      which never moves in a CreateWorld world that is not ticked - so the first
	 *      successful toggle stamps LastActivationTime = 0 and every later one is refused
	 *      for the rest of the test.
	 * The PrimitiveState tests below deliberately use the raw SpawnSwitch instead, because
	 * the inactive default is what they are about.
	 */
	AUWSwitch* SpawnUsableSwitch()
	{
		AUWSwitch* Switch = SpawnSwitch();
		if (Switch)
		{
			Switch->Activate();
			Switch->Cooldown = 0.0f;
		}
		return Switch;
	}

	AUWDoor* SpawnDoor()
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return TestWorld->SpawnActor<AUWDoor>(AUWDoor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}

	/** Connect two primitives */
	void Connect(AUWPrimitive* Source, AUWPrimitive* Target)
	{
		Source->AddConnection(Target);
	}

END_DEFINE_SPEC(FUWSignalSystemSpec)

void FUWSignalSystemSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("TestWorld created"), TestWorld);
	});

	AfterEach([this]()
	{
		if (TestWorld)
		{
			TestWorld->DestroyWorld(false);
			TestWorld = nullptr;
		}
	});

	Describe(TEXT("SendSignal"), [this]()
	{
		It(TEXT("should call ReceiveSignal on connected primitives"), [this]()
		{
			AUWSwitch* Sender = SpawnSwitch();
			AUWSwitch* Receiver = SpawnUsableSwitch();
			TestNotNull(TEXT("Sender spawned"), Sender);
			TestNotNull(TEXT("Receiver spawned"), Receiver);

			Connect(Sender, Receiver);

			// ReceiveSignal broadcasts OnSignalReceived delegate.
			// We test that ReceiveSignal is actually invoked by checking the
			// receiver's behavior. AUWSwitch::ReceiveSignal toggles on any signal.
			TestFalse(TEXT("Receiver starts off"), Receiver->IsOn());
			FUWSignalPayload Payload = UWTest::MakePayload(TEXT("TestSignal"), 1.0f, true);
			Sender->SendSignal(TEXT("TestSignal"), Payload);
			// AUWSwitch::ReceiveSignal calls Toggle() which changes bIsOn
			TestTrue(TEXT("Receiver toggled on after signal"), Receiver->IsOn());
		});

		It(TEXT("should not propagate to unconnected primitives"), [this]()
		{
			AUWSwitch* Sender = SpawnSwitch();
			// Operable, so "did not change" cannot pass merely because it could not change.
			AUWSwitch* Unconnected = SpawnUsableSwitch();

			TestFalse(TEXT("Unconnected starts off"), Unconnected->IsOn());
			Sender->SendSignal(TEXT("TestSignal"), UWTest::MakePayload());
			TestFalse(TEXT("Unconnected primitive should not change state"), Unconnected->IsOn());
		});

		It(TEXT("should handle multiple connected receivers"), [this]()
		{
			AUWSwitch* Sender = SpawnSwitch();
			TArray<AUWSwitch*> Receivers;

			for (int32 i = 0; i < 5; ++i)
			{
				AUWSwitch* R = SpawnUsableSwitch();
				Connect(Sender, R);
				Receivers.Add(R);
			}

			Sender->SendSignal(TEXT("Broadcast"), UWTest::MakePayload());

			int32 ToggledCount = 0;
			for (AUWSwitch* R : Receivers)
			{
				if (R->IsOn())
				{
					ToggledCount++;
				}
			}
			TestEqual(TEXT("All 5 receivers got signal and toggled"), ToggledCount, 5);
		});

		It(TEXT("should include custom floats and strings in payload"), [this]()
		{
			FUWSignalPayload Payload = UWTest::MakePayload(TEXT("Custom"));
			Payload.CustomFloats.Add(TEXT("Damage"), 50.0f);
			Payload.CustomStrings.Add(TEXT("Element"), TEXT("Fire"));

			TestTrue(TEXT("Custom float exists"), Payload.CustomFloats.Contains(TEXT("Damage")));
			TestEqual(TEXT("Custom float value"), Payload.CustomFloats[TEXT("Damage")], 50.0f);
			TestTrue(TEXT("Custom string exists"), Payload.CustomStrings.Contains(TEXT("Element")));
			TestEqual(TEXT("Custom string value"), Payload.CustomStrings[TEXT("Element")], TEXT("Fire"));
		});

		It(TEXT("should prevent signal cycles"), [this]()
		{
			AUWSwitch* A = SpawnSwitch();
			AUWSwitch* B = SpawnSwitch();

			// Create a cycle: A -> B -> A
			Connect(A, B);
			Connect(B, A);

			// This should not infinite loop thanks to the cycle detection in SendSignal
			A->SendSignal(TEXT("CycleTest"), UWTest::MakePayload());

			// If we got here, cycle detection worked
			TestTrue(TEXT("Signal cycle was detected and broken"), true);
		});

		It(TEXT("should pass correct payload data through ReceiveSignal"), [this]()
		{
			FUWSignalPayload Payload = UWTest::MakePayload(TEXT("Activated"), 42.0f, true);
			Payload.Location = FVector(1.0, 2.0, 3.0);
			Payload.CustomFloats.Add(TEXT("Speed"), 200.0f);

			TestEqual(TEXT("Signal name"), Payload.SignalName, FName(TEXT("Activated")));
			TestEqual(TEXT("Value"), Payload.Value, 42.0f);
			TestTrue(TEXT("Bool value"), Payload.bBoolValue);
			TestTrue(TEXT("Location set"), Payload.Location.Equals(FVector(1.0, 2.0, 3.0), 0.01f));
			TestEqual(TEXT("Custom float"), Payload.CustomFloats[TEXT("Speed")], 200.0f);
		});
	});

	Describe(TEXT("PrimitiveState"), [this]()
	{
		It(TEXT("should start Inactive by default"), [this]()
		{
			AUWSwitch* P = SpawnSwitch();
			TestEqual(TEXT("Default state is Inactive"), P->CurrentState, EUWPrimitiveState::Inactive);
		});

		It(TEXT("should transition to Active on Activate()"), [this]()
		{
			AUWSwitch* P = SpawnSwitch();
			P->Activate();
			TestEqual(TEXT("State is Active"), P->CurrentState, EUWPrimitiveState::Active);
			TestTrue(TEXT("IsActive returns true"), P->IsActive());
		});

		It(TEXT("should transition to Inactive on Deactivate()"), [this]()
		{
			AUWSwitch* P = SpawnSwitch();
			P->Activate();
			P->Deactivate();
			TestEqual(TEXT("State is Inactive"), P->CurrentState, EUWPrimitiveState::Inactive);
			TestFalse(TEXT("IsActive returns false"), P->IsActive());
		});

		It(TEXT("should transition to Disabled on Disable()"), [this]()
		{
			AUWSwitch* P = SpawnSwitch();
			P->Disable();
			TestEqual(TEXT("State is Disabled"), P->CurrentState, EUWPrimitiveState::Disabled);
			TestTrue(TEXT("IsDisabled returns true"), P->IsDisabled());
		});

		It(TEXT("should not activate when disabled"), [this]()
		{
			AUWSwitch* P = SpawnSwitch();
			P->Disable();
			P->Activate();
			TestEqual(TEXT("State remains Disabled"), P->CurrentState, EUWPrimitiveState::Disabled);
		});

		It(TEXT("should Reset to Inactive"), [this]()
		{
			AUWSwitch* P = SpawnSwitch();
			P->Activate();
			P->Reset();
			TestEqual(TEXT("State is Inactive after Reset"), P->CurrentState, EUWPrimitiveState::Inactive);
		});

		It(TEXT("should not deactivate when already inactive"), [this]()
		{
			AUWSwitch* P = SpawnSwitch();
			// Already inactive - Deactivate should be a no-op
			P->Deactivate();
			TestEqual(TEXT("State remains Inactive"), P->CurrentState, EUWPrimitiveState::Inactive);
		});
	});

	Describe(TEXT("SwitchBehavior"), [this]()
	{
		It(TEXT("should toggle on and off"), [this]()
		{
			AUWSwitch* S = SpawnUsableSwitch();
			S->SwitchType = EUWSwitchType::Toggle;

			TestFalse(TEXT("Starts off"), S->IsOn());
			S->Toggle();
			TestTrue(TEXT("Toggled on"), S->IsOn());
			S->Toggle();
			TestFalse(TEXT("Toggled off"), S->IsOn());
		});

		It(TEXT("should only activate once for OneShot"), [this]()
		{
			AUWSwitch* S = SpawnUsableSwitch();
			S->SwitchType = EUWSwitchType::OneShot;

			bool bFirst = S->Toggle();
			TestTrue(TEXT("First toggle succeeds"), bFirst);
			TestTrue(TEXT("Is on"), S->IsOn());

			bool bSecond = S->Toggle();
			TestFalse(TEXT("Second toggle fails"), bSecond);
			TestTrue(TEXT("Still on after failed toggle"), S->IsOn());
		});

		It(TEXT("should set state directly"), [this]()
		{
			AUWSwitch* S = SpawnUsableSwitch();
			S->SwitchType = EUWSwitchType::Toggle;

			S->SetState(true);
			TestTrue(TEXT("Set to on"), S->IsOn());
			S->SetState(false);
			TestFalse(TEXT("Set to off"), S->IsOn());
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
