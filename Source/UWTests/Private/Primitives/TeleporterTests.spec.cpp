// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Objects/UWTeleporter.h"
#include "Primitives/UWPrimitive.h"
#include "GameplayTagsManager.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWTeleporterSpec, "UEWorlds.Primitives.Teleporter",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	UWorld* TestWorld = nullptr;

	AUWTeleporter* SpawnTeleporter(FVector Location = FVector::ZeroVector)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return TestWorld->SpawnActor<AUWTeleporter>(AUWTeleporter::StaticClass(), Location, FRotator::ZeroRotator, Params);
	}

END_DEFINE_SPEC(FUWTeleporterSpec)

void FUWTeleporterSpec::Define()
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

	Describe(TEXT("Defaults"), [this]()
	{
		It(TEXT("should have Fade mode by default"), [this]()
		{
			AUWTeleporter* Teleporter = SpawnTeleporter();
			TestNotNull(TEXT("Teleporter spawned"), Teleporter);
			if (Teleporter)
			{
				TestEqual(TEXT("Default mode Fade"), Teleporter->TeleportMode, EUWTeleportMode::Fade);
			}
		});

		It(TEXT("should have default cooldown of 1 second"), [this]()
		{
			AUWTeleporter* Teleporter = SpawnTeleporter();
			if (Teleporter)
			{
				TestEqual(TEXT("Cooldown 1.0s"), Teleporter->Cooldown, 1.0f);
			}
		});

		It(TEXT("should teleport on overlap by default"), [this]()
		{
			AUWTeleporter* Teleporter = SpawnTeleporter();
			if (Teleporter)
			{
				TestTrue(TEXT("Teleport on overlap"), Teleporter->bTeleportOnOverlap);
				TestFalse(TEXT("No interaction required"), Teleporter->bRequireInteraction);
			}
		});

		It(TEXT("should be players only by default"), [this]()
		{
			AUWTeleporter* Teleporter = SpawnTeleporter();
			if (Teleporter)
			{
				TestTrue(TEXT("Players only"), Teleporter->bPlayersOnly);
			}
		});
	});

	Describe(TEXT("TeleportMode"), [this]()
	{
		It(TEXT("should have all expected teleport modes"), [this]()
		{
			TestEqual(TEXT("Instant is 0"), (uint8)EUWTeleportMode::Instant, (uint8)0);
			TestEqual(TEXT("Fade is 1"), (uint8)EUWTeleportMode::Fade, (uint8)1);
			TestEqual(TEXT("Portal is 2"), (uint8)EUWTeleportMode::Portal, (uint8)2);
			TestEqual(TEXT("Custom is 3"), (uint8)EUWTeleportMode::Custom, (uint8)3);
		});
	});

	Describe(TEXT("LinkedPair"), [this]()
	{
		It(TEXT("should link two teleporters"), [this]()
		{
			AUWTeleporter* A = SpawnTeleporter(FVector(0.0f, 0.0f, 0.0f));
			AUWTeleporter* B = SpawnTeleporter(FVector(5000.0f, 0.0f, 0.0f));

			if (A && B)
			{
				A->LinkedTeleporter = B;
				B->LinkedTeleporter = A;

				TestTrue(TEXT("A links to B"), A->LinkedTeleporter.Get() == B);
				TestTrue(TEXT("B links to A"), B->LinkedTeleporter.Get() == A);
			}
		});

		It(TEXT("should have no linked teleporter by default"), [this]()
		{
			AUWTeleporter* Teleporter = SpawnTeleporter();
			if (Teleporter)
			{
				TestNull(TEXT("No linked teleporter"), Teleporter->LinkedTeleporter.Get());
			}
		});
	});

	Describe(TEXT("Cooldown"), [this]()
	{
		It(TEXT("should configure custom cooldown"), [this]()
		{
			AUWTeleporter* Teleporter = SpawnTeleporter();
			if (Teleporter)
			{
				Teleporter->Cooldown = 3.0f;
				TestEqual(TEXT("Cooldown set to 3s"), Teleporter->Cooldown, 3.0f);
			}
		});

		It(TEXT("should disable cooldown with zero value"), [this]()
		{
			AUWTeleporter* Teleporter = SpawnTeleporter();
			if (Teleporter)
			{
				Teleporter->Cooldown = 0.0f;
				TestEqual(TEXT("Cooldown disabled"), Teleporter->Cooldown, 0.0f);
			}
		});
	});

	Describe(TEXT("Filter"), [this]()
	{
		It(TEXT("should configure required tags"), [this]()
		{
			AUWTeleporter* Teleporter = SpawnTeleporter();
			if (Teleporter)
			{
				FGameplayTag VIPTag = FGameplayTag::RequestGameplayTag(TEXT("UW.State.Character.Alive"), false);
				if (VIPTag.IsValid())
				{
					Teleporter->RequiredTags.AddTag(VIPTag);
					TestTrue(TEXT("Required tags set"), Teleporter->RequiredTags.HasTag(VIPTag));
				}
				else
				{
					AddWarning(TEXT("UW.State.Character.Alive tag not registered, skipping"));
				}
			}
		});

		It(TEXT("should configure allowed classes"), [this]()
		{
			AUWTeleporter* Teleporter = SpawnTeleporter();
			if (Teleporter)
			{
				Teleporter->bPlayersOnly = false;
				Teleporter->AllowedClasses.Add(APawn::StaticClass());

				TestFalse(TEXT("Not players only"), Teleporter->bPlayersOnly);
				TestEqual(TEXT("1 allowed class"), Teleporter->AllowedClasses.Num(), 1);
			}
		});
	});

	Describe(TEXT("FadeSettings"), [this]()
	{
		It(TEXT("should configure fade transition"), [this]()
		{
			AUWTeleporter* Teleporter = SpawnTeleporter();
			if (Teleporter)
			{
				Teleporter->TeleportMode = EUWTeleportMode::Fade;
				Teleporter->FadeDuration = 0.75f;
				Teleporter->FadeColor = FLinearColor::White;

				TestEqual(TEXT("Fade duration 0.75"), Teleporter->FadeDuration, 0.75f);
				TestTrue(TEXT("Fade color white"),
					Teleporter->FadeColor.Equals(FLinearColor::White));
			}
		});
	});

	Describe(TEXT("VelocityPreservation"), [this]()
	{
		It(TEXT("should configure velocity and rotation preservation"), [this]()
		{
			AUWTeleporter* Teleporter = SpawnTeleporter();
			if (Teleporter)
			{
				TestFalse(TEXT("Default no velocity preserve"), Teleporter->bPreserveVelocity);
				TestFalse(TEXT("Default no rotation preserve"), Teleporter->bPreserveRotation);

				Teleporter->bPreserveVelocity = true;
				Teleporter->bPreserveRotation = true;

				TestTrue(TEXT("Velocity preserved"), Teleporter->bPreserveVelocity);
				TestTrue(TEXT("Rotation preserved"), Teleporter->bPreserveRotation);
			}
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
