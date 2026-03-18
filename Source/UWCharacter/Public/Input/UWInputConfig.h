// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UWInputConfig.generated.h"

class UInputAction;
class UInputMappingContext;

/**
 * Maps an InputAction to a GameplayTag.
 * The tag decouples gameplay code from specific InputAction assets.
 */
USTRUCT(BlueprintType)
struct UWCHARACTER_API FUWInputAction
{
	GENERATED_BODY()

	/** The InputAction asset (created in Content/Input/Actions/) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	TObjectPtr<const UInputAction> InputAction = nullptr;

	/** Tag that identifies this action (e.g., UW.Input.Move) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Meta = (Categories = "UW.Input"))
	FGameplayTag InputTag;
};

/**
 * Platform-specific InputMappingContext configuration.
 * Each entry associates an IMC with a platform/device type so the system
 * can auto-activate the correct bindings at runtime.
 */
USTRUCT(BlueprintType)
struct UWCHARACTER_API FUWPlatformInputConfig
{
	GENERATED_BODY()

	/** The InputMappingContext asset (e.g., IMC_KeyboardMouse, IMC_Gamepad) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	TSoftObjectPtr<UInputMappingContext> MappingContext;

	/** Platform traits that must ALL match for this IMC to activate.
	 *  Empty = always active (fallback/default). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Meta = (Categories = "UW.Platform"))
	FGameplayTagContainer RequiredTraits;

	/** Platform traits that EXCLUDE this IMC (e.g., VR excludes Touch). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Meta = (Categories = "UW.Platform"))
	FGameplayTagContainer ExcludedTraits;

	/** Priority when adding to Enhanced Input subsystem (higher = checked first) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	int32 Priority = 0;

	/** Whether this IMC should auto-activate when matching platform is detected */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	bool bAutoActivate = true;
};

/**
 * Data asset that defines all input bindings for a character/world.
 *
 * Two action categories:
 *   NativeInputActions  — Manually bound in code (move, look, crouch)
 *   AbilityInputActions — Auto-bound to GAS via tag (attack, abilities, items)
 *
 * Plus platform-specific IMC configurations for cross-platform support.
 *
 * Usage:
 *   1. Create InputAction assets in editor (IA_Move, IA_Jump, etc.)
 *   2. Create IMC assets per platform (IMC_KeyboardMouse, IMC_Gamepad, etc.)
 *   3. Create UWInputConfig DataAsset, populate arrays
 *   4. Assign to character or game mode
 */
UCLASS(BlueprintType, Const)
class UWCHARACTER_API UUWInputConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Find a native InputAction by its tag. Returns nullptr if not found. */
	UFUNCTION(BlueprintCallable, Category = "UW|Input")
	const UInputAction* FindNativeInputActionForTag(const FGameplayTag& InputTag, bool bLogNotFound = true) const;

	/** Find an ability InputAction by its tag. Returns nullptr if not found. */
	UFUNCTION(BlueprintCallable, Category = "UW|Input")
	const UInputAction* FindAbilityInputActionForTag(const FGameplayTag& InputTag, bool bLogNotFound = true) const;

	/**
	 * Native actions — bound with specific callbacks in character code.
	 * Movement, camera, crouch, etc.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Meta = (TitleProperty = "InputAction"))
	TArray<FUWInputAction> NativeInputActions;

	/**
	 * Ability actions — auto-bound to GAS.
	 * Attack, abilities, items, emotes, etc.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Meta = (TitleProperty = "InputAction"))
	TArray<FUWInputAction> AbilityInputActions;

	/**
	 * Platform-specific InputMappingContext configurations.
	 * The system auto-activates matching IMCs based on detected platform/device.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Meta = (TitleProperty = "MappingContext"))
	TArray<FUWPlatformInputConfig> PlatformMappings;
};
