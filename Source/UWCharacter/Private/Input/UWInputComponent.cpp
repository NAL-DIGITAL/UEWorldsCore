// Copyright NALWorlds Team. All Rights Reserved.

#include "Input/UWInputComponent.h"
#include "Input/UWInputTags.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "IXRTrackingSystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(UWInputComponent)

void UUWInputComponent::AddInputMappings(const UUWInputConfig* InputConfig,
                                          UEnhancedInputLocalPlayerSubsystem* Subsystem)
{
	if (!InputConfig || !Subsystem)
	{
		return;
	}

	const FGameplayTagContainer CurrentTraits = GetCurrentPlatformTraits();

	for (const FUWPlatformInputConfig& PlatformConfig : InputConfig->PlatformMappings)
	{
		if (!PlatformConfig.bAutoActivate)
		{
			continue;
		}

		// Check required traits (all must match)
		if (PlatformConfig.RequiredTraits.Num() > 0 && !CurrentTraits.HasAll(PlatformConfig.RequiredTraits))
		{
			continue;
		}

		// Check excluded traits (none must match)
		if (PlatformConfig.ExcludedTraits.Num() > 0 && CurrentTraits.HasAny(PlatformConfig.ExcludedTraits))
		{
			continue;
		}

		UInputMappingContext* IMC = PlatformConfig.MappingContext.LoadSynchronous();
		if (IMC)
		{
			FModifyContextOptions Options;
			Options.bIgnoreAllPressedKeysUntilRelease = false;
			Subsystem->AddMappingContext(IMC, PlatformConfig.Priority, Options);
			ActiveMappingContexts.Add(IMC);
		}
	}
}

void UUWInputComponent::RemoveInputMappings(const UUWInputConfig* InputConfig,
                                              UEnhancedInputLocalPlayerSubsystem* Subsystem)
{
	if (!Subsystem)
	{
		return;
	}

	for (UInputMappingContext* IMC : ActiveMappingContexts)
	{
		if (IMC)
		{
			Subsystem->RemoveMappingContext(IMC);
		}
	}

	ActiveMappingContexts.Empty();
}

void UUWInputComponent::RemoveBinds(TArray<uint32>& BindHandles)
{
	for (const uint32 Handle : BindHandles)
	{
		RemoveBindingByHandle(Handle);
	}
	BindHandles.Reset();
}

FGameplayTagContainer UUWInputComponent::GetCurrentPlatformTraits() const
{
	FGameplayTagContainer Traits;

	// Detect VR first (takes priority)
	if (GEngine && GEngine->XRSystem.IsValid() && GEngine->XRSystem->IsHeadTrackingAllowed())
	{
		Traits.AddTag(UWTags::Platform_Input_VR);

#if PLATFORM_ANDROID
		// Quest runs on Android
		Traits.AddTag(UWTags::Platform_VR_Quest);
#else
		Traits.AddTag(UWTags::Platform_VR_PCVR);
#endif
		return Traits;
	}

	// Use FPlatformMisc for runtime platform detection (works across all targets)
	const FString PlatformName = FPlatformMisc::GetUBTPlatform();

	if (PlatformName == TEXT("Win64") || PlatformName == TEXT("Mac") || PlatformName == TEXT("Linux"))
	{
		// Desktop — supports both keyboard/mouse and gamepad
		Traits.AddTag(UWTags::Platform_Input_KeyboardMouse);
		Traits.AddTag(UWTags::Platform_Input_Gamepad);
	}
	else if (PlatformName == TEXT("XboxOne") || PlatformName == TEXT("XSX"))
	{
		Traits.AddTag(UWTags::Platform_Input_Gamepad);
		Traits.AddTag(UWTags::Platform_Console_Xbox);
	}
	else if (PlatformName == TEXT("PS4") || PlatformName == TEXT("PS5"))
	{
		Traits.AddTag(UWTags::Platform_Input_Gamepad);
		Traits.AddTag(UWTags::Platform_Console_PlayStation);
	}
	else if (PlatformName == TEXT("Switch"))
	{
		Traits.AddTag(UWTags::Platform_Input_Gamepad);
		Traits.AddTag(UWTags::Platform_Console_Switch);
	}
	else if (PlatformName == TEXT("IOS"))
	{
		Traits.AddTag(UWTags::Platform_Input_Touch);
		Traits.AddTag(UWTags::Platform_Mobile_iOS);
	}
	else if (PlatformName == TEXT("Android"))
	{
		// Android can be mobile or Quest — VR case handled above
		Traits.AddTag(UWTags::Platform_Input_Touch);
		Traits.AddTag(UWTags::Platform_Mobile_Android);
	}
	else
	{
		// Unknown platform — assume desktop
		Traits.AddTag(UWTags::Platform_Input_KeyboardMouse);
		Traits.AddTag(UWTags::Platform_Input_Gamepad);
	}

	return Traits;
}
