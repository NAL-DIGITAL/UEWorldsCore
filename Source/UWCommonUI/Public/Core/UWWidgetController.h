// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "UWWidgetController.generated.h"

class APlayerController;
class APlayerState;
class UAbilitySystemComponent;
class UAttributeSet;

/**
 * Params for initializing a widget controller.
 */
USTRUCT(BlueprintType)
struct UWCOMMONUI_API FUWWidgetControllerParams
{
	GENERATED_BODY()

	FUWWidgetControllerParams() {}
	FUWWidgetControllerParams(APlayerController* InPC, APlayerState* InPS, UAbilitySystemComponent* InASC)
		: PlayerController(InPC), PlayerState(InPS), AbilitySystemComponent(InASC) {}

	UPROPERTY(BlueprintReadWrite, Category = "WidgetController")
	TObjectPtr<APlayerController> PlayerController = nullptr;

	UPROPERTY(BlueprintReadWrite, Category = "WidgetController")
	TObjectPtr<APlayerState> PlayerState = nullptr;

	UPROPERTY(BlueprintReadWrite, Category = "WidgetController")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent = nullptr;
};

/**
 * Base widget controller — decouples UI widgets from gameplay systems.
 * Pattern from Aura's UAuraWidgetController.
 *
 * Widget controllers serve as the bridge between UI and gameplay:
 * 1. Widgets create/receive a controller
 * 2. Controller binds to gameplay delegates (GAS attributes, game state, etc.)
 * 3. Controller broadcasts changes via its own delegates
 * 4. Widgets listen to controller delegates — never directly to gameplay
 *
 * This decoupling means:
 * - Widgets can be tested with mock controllers
 * - Gameplay changes don't require widget changes
 * - Multiple widgets can share one controller
 */
UCLASS(BlueprintType, Blueprintable)
class UWCOMMONUI_API UUWWidgetController : public UObject
{
	GENERATED_BODY()

public:
	/**
	 * Initialize the controller with gameplay references.
	 * Call this before BroadcastInitialValues.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|UI|Controller")
	void SetWidgetControllerParams(const FUWWidgetControllerParams& Params);

	/**
	 * Broadcast all current values to listening widgets.
	 * Call after widgets have bound to this controller's delegates.
	 * Override in subclasses to broadcast specific data.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|UI|Controller")
	virtual void BroadcastInitialValues();

	/**
	 * Bind to gameplay delegates (attribute changes, game state, etc.).
	 * Override in subclasses to bind specific callbacks.
	 * Called automatically after SetWidgetControllerParams.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|UI|Controller")
	virtual void BindCallbacksToDependencies();

	// --- Getters ---

	UFUNCTION(BlueprintPure, Category = "UW|UI|Controller")
	APlayerController* GetPlayerController() const { return PlayerController.Get(); }

	UFUNCTION(BlueprintPure, Category = "UW|UI|Controller")
	APlayerState* GetPlayerState() const { return PlayerState.Get(); }

	UFUNCTION(BlueprintPure, Category = "UW|UI|Controller")
	UAbilitySystemComponent* GetASC() const { return AbilitySystemComponent.Get(); }

protected:
	UPROPERTY(BlueprintReadOnly, Category = "WidgetController")
	TObjectPtr<APlayerController> PlayerController;

	UPROPERTY(BlueprintReadOnly, Category = "WidgetController")
	TObjectPtr<APlayerState> PlayerState;

	UPROPERTY(BlueprintReadOnly, Category = "WidgetController")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;
};
