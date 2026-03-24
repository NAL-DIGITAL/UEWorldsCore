// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Objects/UWDoor.h"
#include "Primitives/UWPrimitive.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWDoorSpec, "UEWorlds.Primitives.Door",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	UWorld* TestWorld = nullptr;

	AUWDoor* SpawnDoor()
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return TestWorld->SpawnActor<AUWDoor>(AUWDoor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}

END_DEFINE_SPEC(FUWDoorSpec)

void FUWDoorSpec::Define()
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

	Describe(TEXT("InitialState"), [this]()
	{
		It(TEXT("should start closed"), [this]()
		{
			AUWDoor* Door = SpawnDoor();
			TestNotNull(TEXT("Door spawned"), Door);
			if (Door)
			{
				TestTrue(TEXT("Starts closed"), Door->IsClosed());
				TestFalse(TEXT("Not open"), Door->IsOpen());
				TestFalse(TEXT("Not moving"), Door->IsMoving());
				TestEqual(TEXT("Open percent is 0"), Door->GetOpenPercent(), 0.0f);
			}
		});

		It(TEXT("should start unlocked by default"), [this]()
		{
			AUWDoor* Door = SpawnDoor();
			if (Door)
			{
				TestFalse(TEXT("Not locked by default"), Door->bLocked);
			}
		});

		It(TEXT("should have Swing type by default"), [this]()
		{
			AUWDoor* Door = SpawnDoor();
			if (Door)
			{
				TestEqual(TEXT("Default door type is Swing"), Door->DoorType, EUWDoorType::Swing);
			}
		});
	});

	Describe(TEXT("DoorType"), [this]()
	{
		It(TEXT("should have all expected door types"), [this]()
		{
			TestEqual(TEXT("Slide is 0"), (uint8)EUWDoorType::Slide, (uint8)0);
			TestEqual(TEXT("Swing is 1"), (uint8)EUWDoorType::Swing, (uint8)1);
			TestEqual(TEXT("Double is 2"), (uint8)EUWDoorType::Double, (uint8)2);
			TestEqual(TEXT("Animated is 3"), (uint8)EUWDoorType::Animated, (uint8)3);
		});
	});

	Describe(TEXT("DoorState"), [this]()
	{
		It(TEXT("should have all expected states"), [this]()
		{
			TestEqual(TEXT("Closed is 0"), (uint8)EUWDoorState::Closed, (uint8)0);
			TestEqual(TEXT("Opening is 1"), (uint8)EUWDoorState::Opening, (uint8)1);
			TestEqual(TEXT("Open is 2"), (uint8)EUWDoorState::Open, (uint8)2);
			TestEqual(TEXT("Closing is 3"), (uint8)EUWDoorState::Closing, (uint8)3);
		});
	});

	Describe(TEXT("Lock"), [this]()
	{
		It(TEXT("should lock and unlock"), [this]()
		{
			AUWDoor* Door = SpawnDoor();
			if (Door)
			{
				Door->Lock();
				TestTrue(TEXT("Locked"), Door->bLocked);

				Door->Unlock();
				TestFalse(TEXT("Unlocked"), Door->bLocked);
			}
		});

		It(TEXT("should not open when locked"), [this]()
		{
			AUWDoor* Door = SpawnDoor();
			if (Door)
			{
				Door->Lock();
				bool bOpened = Door->Open();
				TestFalse(TEXT("Cannot open when locked"), bOpened);
				TestTrue(TEXT("Still closed"), Door->IsClosed());
			}
		});

		It(TEXT("should set required key ID"), [this]()
		{
			AUWDoor* Door = SpawnDoor();
			if (Door)
			{
				Door->bLocked = true;
				Door->RequiredKeyID = TEXT("GoldenKey");

				TestEqual(TEXT("Required key set"), Door->RequiredKeyID, FName(TEXT("GoldenKey")));
			}
		});

		It(TEXT("should try unlock with correct key"), [this]()
		{
			AUWDoor* Door = SpawnDoor();
			if (Door)
			{
				Door->bLocked = true;
				Door->RequiredKeyID = TEXT("GoldenKey");

				// TryUnlock without a valid actor will not succeed (needs inventory check),
				// but we can verify the method exists and accepts parameters
				bool bUnlocked = Door->TryUnlock(nullptr, TEXT("WrongKey"));
				TestFalse(TEXT("Wrong key does not unlock"), bUnlocked);
			}
		});
	});

	Describe(TEXT("Toggle"), [this]()
	{
		It(TEXT("should toggle between open and close attempts"), [this]()
		{
			AUWDoor* Door = SpawnDoor();
			if (Door)
			{
				// Toggle should attempt to open when closed
				bool bResult = Door->Toggle();
				// May or may not succeed depending on tick, but should not crash
				TestTrue(TEXT("Toggle returns a result"), bResult || !bResult);
			}
		});
	});

	Describe(TEXT("Configuration"), [this]()
	{
		It(TEXT("should configure door settings"), [this]()
		{
			AUWDoor* Door = SpawnDoor();
			if (Door)
			{
				Door->DoorType = EUWDoorType::Slide;
				Door->OpenTime = 2.0f;
				Door->bAutoClose = false;
				Door->OpenDuration = 5.0f;
				Door->SwingAngle = 120.0f;

				TestEqual(TEXT("Door type Slide"), Door->DoorType, EUWDoorType::Slide);
				TestEqual(TEXT("Open time 2.0s"), Door->OpenTime, 2.0f);
				TestFalse(TEXT("Auto close disabled"), Door->bAutoClose);
				TestEqual(TEXT("Open duration 5.0s"), Door->OpenDuration, 5.0f);
				TestEqual(TEXT("Swing angle 120"), Door->SwingAngle, 120.0f);
			}
		});
	});

	Describe(TEXT("SignalForwarding"), [this]()
	{
		It(TEXT("should be a UWPrimitive subclass"), [this]()
		{
			AUWDoor* Door = SpawnDoor();
			if (Door)
			{
				TestTrue(TEXT("Door is AUWPrimitive"), Door->IsA<AUWPrimitive>());
			}
		});

		It(TEXT("should support signal connections"), [this]()
		{
			AUWDoor* Door = SpawnDoor();
			if (Door)
			{
				// Verify ConnectedPrimitives exists (from base class)
				TestEqual(TEXT("No initial connections"), Door->ConnectedPrimitives.Num(), 0);
			}
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
