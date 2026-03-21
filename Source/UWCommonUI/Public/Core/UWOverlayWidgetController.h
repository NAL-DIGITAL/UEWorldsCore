// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Core/UWWidgetController.h"
#include "GameplayEffectTypes.h"
#include "UWOverlayWidgetController.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAttributeValueChanged, float, NewValue);

/**
 * Widget controller for the main gameplay overlay HUD.
 * Broadcasts health, stamina, and shield changes to UI widgets.
 */
UCLASS(BlueprintType, Blueprintable)
class UWCOMMONUI_API UUWOverlayWidgetController : public UUWWidgetController
{
	GENERATED_BODY()

public:
	virtual void BroadcastInitialValues() override;
	virtual void BindCallbacksToDependencies() override;

	// --- Delegates for UI binding ---

	UPROPERTY(BlueprintAssignable, Category = "UW|UI|Overlay")
	FOnAttributeValueChanged OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|UI|Overlay")
	FOnAttributeValueChanged OnMaxHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|UI|Overlay")
	FOnAttributeValueChanged OnStaminaChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|UI|Overlay")
	FOnAttributeValueChanged OnMaxStaminaChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|UI|Overlay")
	FOnAttributeValueChanged OnShieldChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|UI|Overlay")
	FOnAttributeValueChanged OnMaxShieldChanged;

protected:
	void OnAttributeChanged(const FOnAttributeChangeData& Data) const;
};
