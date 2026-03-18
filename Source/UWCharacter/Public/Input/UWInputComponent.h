// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "EnhancedInputComponent.h"
#include "Input/UWInputConfig.h"
#include "UWInputComponent.generated.h"

class UEnhancedInputLocalPlayerSubsystem;

/**
 * Enhanced Input component with tag-based binding.
 *
 * Extends UEnhancedInputComponent to add:
 *   - BindNativeAction: bind an InputAction by tag (for move, look, crouch)
 *   - BindAbilityActions: auto-bind all ability InputActions to GAS bridge callbacks
 *   - Platform IMC management: add/remove InputMappingContexts based on platform
 *   - Key rebinding: apply custom key overrides from saved settings
 *
 * Set as DefaultInputComponentClass in project settings or assign via character.
 */
UCLASS(Config = Input)
class UWCHARACTER_API UUWInputComponent : public UEnhancedInputComponent
{
	GENERATED_BODY()

public:
	/**
	 * Add platform-appropriate InputMappingContexts from the config.
	 * Also applies any saved custom key overrides.
	 */
	void AddInputMappings(const UUWInputConfig* InputConfig, UEnhancedInputLocalPlayerSubsystem* Subsystem);

	/** Remove all InputMappingContexts that were added by this component. */
	void RemoveInputMappings(const UUWInputConfig* InputConfig, UEnhancedInputLocalPlayerSubsystem* Subsystem);

	/**
	 * Bind a single native action by tag.
	 * Looks up the InputAction in Config by tag, then calls BindAction.
	 *
	 * @param InputConfig     DataAsset containing the tag→action mapping
	 * @param InputTag        Tag to look up (e.g., UW.Input.Move)
	 * @param TriggerEvent    When to fire (Triggered, Started, Completed, etc.)
	 * @param Object          The object to call the function on
	 * @param Func            Member function pointer
	 * @param bLogIfNotFound  Log warning if tag not found in config
	 */
	template <class UserClass, typename FuncType>
	void BindNativeAction(const UUWInputConfig* InputConfig, const FGameplayTag& InputTag,
	                      ETriggerEvent TriggerEvent, UserClass* Object, FuncType Func,
	                      bool bLogIfNotFound = true);

	/**
	 * Auto-bind all ability actions from config to GAS bridge callbacks.
	 * For each AbilityInputAction in config:
	 *   Triggered → PressedFunc(InputTag)
	 *   Completed → ReleasedFunc(InputTag)
	 *
	 * @param InputConfig   DataAsset with AbilityInputActions array
	 * @param Object        Object to call pressed/released on
	 * @param PressedFunc   Called on Triggered (receives the InputTag)
	 * @param ReleasedFunc  Called on Completed (receives the InputTag)
	 * @param BindHandles   Output: handles for later removal
	 */
	template <class UserClass, typename PressedFuncType, typename ReleasedFuncType>
	void BindAbilityActions(const UUWInputConfig* InputConfig, UserClass* Object,
	                        PressedFuncType PressedFunc, ReleasedFuncType ReleasedFunc,
	                        TArray<uint32>& BindHandles);

	/** Remove bindings by handle */
	void RemoveBinds(TArray<uint32>& BindHandles);

private:
	/** Track which IMCs we added so we can remove them */
	TArray<TObjectPtr<UInputMappingContext>> ActiveMappingContexts;

	/** Detect current platform traits */
	FGameplayTagContainer GetCurrentPlatformTraits() const;
};

// ========== Template Implementations ==========

template <class UserClass, typename FuncType>
void UUWInputComponent::BindNativeAction(const UUWInputConfig* InputConfig, const FGameplayTag& InputTag,
                                          ETriggerEvent TriggerEvent, UserClass* Object, FuncType Func,
                                          bool bLogIfNotFound)
{
	check(InputConfig);
	if (const UInputAction* IA = InputConfig->FindNativeInputActionForTag(InputTag, bLogIfNotFound))
	{
		BindAction(IA, TriggerEvent, Object, Func);
	}
}

template <class UserClass, typename PressedFuncType, typename ReleasedFuncType>
void UUWInputComponent::BindAbilityActions(const UUWInputConfig* InputConfig, UserClass* Object,
                                            PressedFuncType PressedFunc, ReleasedFuncType ReleasedFunc,
                                            TArray<uint32>& BindHandles)
{
	check(InputConfig);

	for (const FUWInputAction& Action : InputConfig->AbilityInputActions)
	{
		if (Action.InputAction && Action.InputTag.IsValid())
		{
			if (PressedFunc)
			{
				BindHandles.Add(
					BindAction(Action.InputAction, ETriggerEvent::Triggered,
					           Object, PressedFunc, Action.InputTag).GetHandle());
			}
			if (ReleasedFunc)
			{
				BindHandles.Add(
					BindAction(Action.InputAction, ETriggerEvent::Completed,
					           Object, ReleasedFunc, Action.InputTag).GetHandle());
			}
		}
	}
}
