// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Core/UWHandTypes.h"
#include "UWHandProvider.generated.h"

/**
 * UInterface wrapper for IUWHandProvider.
 */
UINTERFACE(MinimalAPI, Blueprintable, meta = (CannotImplementInterfaceInBlueprint))
class UUWHandProvider : public UInterface
{
	GENERATED_BODY()
};

/**
 * Unified hand input abstraction.
 *
 * Implemented by:
 *   - UUWDesktopHandProvider  (mouse → virtual hand, in UWCharacter)
 *   - UUWVRHandProvider       (VRExpansion controllers → hand, private in UWCharacter)
 *
 * Consumed by:
 *   - UUWLGUIRaycasterSource  (hand → LGUI raycast, in UWCommonUI)
 *   - VRExpansion grip bridge  (hand → grip commands)
 *   - Game code via TScriptInterface<IUWHandProvider>
 */
class UEWORLDSCORE_API IUWHandProvider
{
	GENERATED_BODY()

public:
	/** Desktop, VR, or AI */
	virtual EUWHandMode GetHandMode() const = 0;

	/** Full state snapshot for the given hand */
	virtual FUWHandState GetHandState(EUWHand Hand) const = 0;

	/** Pointer ray origin in world space */
	virtual FVector GetPointerOrigin(EUWHand Hand) const = 0;

	/** Pointer ray direction in world space (normalized) */
	virtual FVector GetPointerDirection(EUWHand Hand) const = 0;

	/** True if grip button/trigger is held */
	virtual bool IsGripPressed(EUWHand Hand) const = 0;

	/** True if primary trigger/select is pressed */
	virtual bool IsTriggerPressed(EUWHand Hand) const = 0;

	/** True if hand position is valid (tracked / mouse on screen) */
	virtual bool IsHandTracking(EUWHand Hand) const = 0;
};
