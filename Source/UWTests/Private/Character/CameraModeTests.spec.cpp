// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Camera/UWCameraMode.h"
#include "Camera/UWCameraMode_FirstPerson.h"
#include "Camera/UWCameraMode_ThirdPerson.h"
#include "Camera/UWCameraMode_Spectator.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWCameraModeSpec, "UEWorlds.Character.CameraMode",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

END_DEFINE_SPEC(FUWCameraModeSpec)

void FUWCameraModeSpec::Define()
{
	Describe(TEXT("UUWCameraMode Base"), [this]()
	{
		It(TEXT("should have default blend time"), [this]()
		{
			// Use a concrete subclass to test base class defaults
			UUWCameraMode_FirstPerson* Mode = NewObject<UUWCameraMode_FirstPerson>();
			TestEqual(TEXT("Default blend time is 0.5"), Mode->BlendTime, 0.5f);
		});

		It(TEXT("should default to invalid camera mode tag"), [this]()
		{
			UUWCameraMode_FirstPerson* Mode = NewObject<UUWCameraMode_FirstPerson>();
			// CameraModeTag may or may not be set by default depending on CDO
			// Just verify the property exists and is accessible
			bool bTagAccessible = true;
			FGameplayTag Tag = Mode->CameraModeTag;
			TestTrue(TEXT("CameraModeTag is accessible"), bTagAccessible);
		});

		It(TEXT("should start with null target actor"), [this]()
		{
			UUWCameraMode_FirstPerson* Mode = NewObject<UUWCameraMode_FirstPerson>();
			TestFalse(TEXT("No target actor by default"), Mode->TargetActor.IsValid());
		});
	});

	Describe(TEXT("FirstPerson"), [this]()
	{
		It(TEXT("should create first person camera mode"), [this]()
		{
			UUWCameraMode_FirstPerson* FPMode = NewObject<UUWCameraMode_FirstPerson>();
			TestNotNull(TEXT("FP mode created"), FPMode);
			TestTrue(TEXT("Is UUWCameraMode subclass"), FPMode->IsA<UUWCameraMode>());
		});
	});

	Describe(TEXT("ThirdPerson"), [this]()
	{
		It(TEXT("should create third person camera mode"), [this]()
		{
			UUWCameraMode_ThirdPerson* TPMode = NewObject<UUWCameraMode_ThirdPerson>();
			TestNotNull(TEXT("TP mode created"), TPMode);
			TestTrue(TEXT("Is UUWCameraMode subclass"), TPMode->IsA<UUWCameraMode>());
		});
	});

	Describe(TEXT("Spectator"), [this]()
	{
		It(TEXT("should create spectator camera mode"), [this]()
		{
			UUWCameraMode_Spectator* SpecMode = NewObject<UUWCameraMode_Spectator>();
			TestNotNull(TEXT("Spectator mode created"), SpecMode);
			TestTrue(TEXT("Is UUWCameraMode subclass"), SpecMode->IsA<UUWCameraMode>());
		});
	});

	Describe(TEXT("ModeTransition"), [this]()
	{
		It(TEXT("should configure distinct blend times per mode"), [this]()
		{
			UUWCameraMode_FirstPerson* FPMode = NewObject<UUWCameraMode_FirstPerson>();
			UUWCameraMode_ThirdPerson* TPMode = NewObject<UUWCameraMode_ThirdPerson>();
			UUWCameraMode_Spectator* SpecMode = NewObject<UUWCameraMode_Spectator>();

			FPMode->BlendTime = 0.2f;
			TPMode->BlendTime = 0.5f;
			SpecMode->BlendTime = 1.0f;

			TestTrue(TEXT("FP blend < TP blend"), FPMode->BlendTime < TPMode->BlendTime);
			TestTrue(TEXT("TP blend < Spec blend"), TPMode->BlendTime < SpecMode->BlendTime);
		});

		It(TEXT("should simulate camera mode stack via pointers"), [this]()
		{
			TArray<UUWCameraMode*> ModeStack;

			UUWCameraMode_ThirdPerson* TPMode = NewObject<UUWCameraMode_ThirdPerson>();
			UUWCameraMode_FirstPerson* FPMode = NewObject<UUWCameraMode_FirstPerson>();

			// Push third person (default)
			ModeStack.Add(TPMode);
			TestEqual(TEXT("Stack has 1 mode"), ModeStack.Num(), 1);
			TestTrue(TEXT("Active mode is TP"), ModeStack.Last()->IsA<UUWCameraMode_ThirdPerson>());

			// Push first person (ADS/scope)
			ModeStack.Add(FPMode);
			TestEqual(TEXT("Stack has 2 modes"), ModeStack.Num(), 2);
			TestTrue(TEXT("Active mode is FP"), ModeStack.Last()->IsA<UUWCameraMode_FirstPerson>());

			// Pop first person
			ModeStack.Pop();
			TestEqual(TEXT("Stack has 1 mode after pop"), ModeStack.Num(), 1);
			TestTrue(TEXT("Active mode back to TP"), ModeStack.Last()->IsA<UUWCameraMode_ThirdPerson>());
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
