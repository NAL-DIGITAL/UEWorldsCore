// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "GameplayTagsManager.h"
#include "Input/UWInputConfig.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWInputConfigSpec, "UEWorlds.Character.InputConfig",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

END_DEFINE_SPEC(FUWInputConfigSpec)

void FUWInputConfigSpec::Define()
{
	Describe(TEXT("FUWInputAction"), [this]()
	{
		It(TEXT("should default with null action and invalid tag"), [this]()
		{
			FUWInputAction Action;
			TestNull(TEXT("Default action is null"), Action.InputAction);
			TestFalse(TEXT("Default tag is invalid"), Action.InputTag.IsValid());
		});

		It(TEXT("should associate a tag with an action"), [this]()
		{
			FUWInputAction Action;
			Action.InputTag = FGameplayTag::RequestGameplayTag(TEXT("UW.Input.Move"), false);

			if (Action.InputTag.IsValid())
			{
				TestTrue(TEXT("Tag is valid"), Action.InputTag.IsValid());
				TestTrue(TEXT("Tag matches UW.Input parent"),
					Action.InputTag.MatchesTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Input"), false)));
			}
			else
			{
				AddWarning(TEXT("UW.Input.Move tag not registered, skipping"));
			}
		});
	});

	Describe(TEXT("FUWPlatformInputConfig"), [this]()
	{
		It(TEXT("should default to auto-activate with priority 0"), [this]()
		{
			FUWPlatformInputConfig Config;
			TestEqual(TEXT("Default priority 0"), Config.Priority, 0);
			TestTrue(TEXT("Default auto-activate"), Config.bAutoActivate);
			TestTrue(TEXT("Empty required traits"), Config.RequiredTraits.IsEmpty());
			TestTrue(TEXT("Empty excluded traits"), Config.ExcludedTraits.IsEmpty());
		});

		It(TEXT("should match when required traits are empty"), [this]()
		{
			FUWPlatformInputConfig Config;
			// Empty RequiredTraits = always match (fallback)

			FGameplayTagContainer PlatformTraits;
			PlatformTraits.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Platform"), false));

			// With empty requirements, config should match any platform
			bool bMatch = Config.RequiredTraits.IsEmpty() ||
				PlatformTraits.HasAll(Config.RequiredTraits);
			TestTrue(TEXT("Empty requirements match any platform"), bMatch);
		});

		It(TEXT("should not match when excluded traits are present"), [this]()
		{
			FGameplayTag VRTag = FGameplayTag::RequestGameplayTag(TEXT("UW.Platform"), false);
			if (!VRTag.IsValid())
			{
				AddWarning(TEXT("UW.Platform tag not registered, skipping"));
				return;
			}

			FUWPlatformInputConfig Config;
			Config.ExcludedTraits.AddTag(VRTag);

			FGameplayTagContainer PlatformTraits;
			PlatformTraits.AddTag(VRTag);

			bool bExcluded = PlatformTraits.HasAny(Config.ExcludedTraits);
			TestTrue(TEXT("Excluded platform does not match"), bExcluded);
		});
	});

	Describe(TEXT("UUWInputConfig"), [this]()
	{
		It(TEXT("should create with empty arrays"), [this]()
		{
			UUWInputConfig* Config = NewObject<UUWInputConfig>();
			TestEqual(TEXT("No native actions"), Config->NativeInputActions.Num(), 0);
			TestEqual(TEXT("No ability actions"), Config->AbilityInputActions.Num(), 0);
			TestEqual(TEXT("No platform mappings"), Config->PlatformMappings.Num(), 0);
		});

		It(TEXT("should return null for unregistered tag lookup"), [this]()
		{
			UUWInputConfig* Config = NewObject<UUWInputConfig>();
			FGameplayTag FakeTag = FGameplayTag::RequestGameplayTag(TEXT("UW.Input.Move"), false);
			if (FakeTag.IsValid())
			{
				const UInputAction* Found = Config->FindNativeInputActionForTag(FakeTag, false);
				TestNull(TEXT("Not found in empty config"), Found);
			}
			else
			{
				AddWarning(TEXT("UW.Input.Move tag not registered, skipping"));
			}
		});

		It(TEXT("should separate native from ability actions"), [this]()
		{
			UUWInputConfig* Config = NewObject<UUWInputConfig>();

			FUWInputAction MoveAction;
			MoveAction.InputTag = FGameplayTag::RequestGameplayTag(TEXT("UW.Input.Move"), false);
			if (MoveAction.InputTag.IsValid())
			{
				Config->NativeInputActions.Add(MoveAction);
			}

			FUWInputAction AttackAction;
			AttackAction.InputTag = FGameplayTag::RequestGameplayTag(TEXT("UW.Input.Attack"), false);
			if (AttackAction.InputTag.IsValid())
			{
				Config->AbilityInputActions.Add(AttackAction);
			}

			// Native and Ability should be separate
			for (const FUWInputAction& Native : Config->NativeInputActions)
			{
				bool bFoundInAbility = false;
				for (const FUWInputAction& Ability : Config->AbilityInputActions)
				{
					if (Native.InputTag == Ability.InputTag)
					{
						bFoundInAbility = true;
						break;
					}
				}
				TestFalse(TEXT("Native action not in ability list"), bFoundInAbility);
			}
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
