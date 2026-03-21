// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWWidgetController.h"

void UUWWidgetController::SetWidgetControllerParams(const FUWWidgetControllerParams& Params)
{
	PlayerController = Params.PlayerController;
	PlayerState = Params.PlayerState;
	AbilitySystemComponent = Params.AbilitySystemComponent;

	BindCallbacksToDependencies();
}

void UUWWidgetController::BroadcastInitialValues()
{
	// Override in subclasses to broadcast current attribute values,
	// game state, inventory contents, etc. to listening widgets.
}

void UUWWidgetController::BindCallbacksToDependencies()
{
	// Override in subclasses to bind to:
	// - Attribute change delegates on ASC
	// - Game state change delegates
	// - Inventory change delegates
	// - etc.
}
