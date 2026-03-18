// Copyright NALWorlds Team. All Rights Reserved.

#include "Input/UWInputConfig.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(UWInputConfig)

const UInputAction* UUWInputConfig::FindNativeInputActionForTag(const FGameplayTag& InputTag, bool bLogNotFound) const
{
	for (const FUWInputAction& Action : NativeInputActions)
	{
		if (Action.InputAction && Action.InputTag == InputTag)
		{
			return Action.InputAction;
		}
	}

	if (bLogNotFound)
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWInputConfig: Native InputAction not found for tag [%s] in config [%s]"),
		       *InputTag.ToString(), *GetNameSafe(this));
	}

	return nullptr;
}

const UInputAction* UUWInputConfig::FindAbilityInputActionForTag(const FGameplayTag& InputTag, bool bLogNotFound) const
{
	for (const FUWInputAction& Action : AbilityInputActions)
	{
		if (Action.InputAction && Action.InputTag == InputTag)
		{
			return Action.InputAction;
		}
	}

	if (bLogNotFound)
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWInputConfig: Ability InputAction not found for tag [%s] in config [%s]"),
		       *InputTag.ToString(), *GetNameSafe(this));
	}

	return nullptr;
}
