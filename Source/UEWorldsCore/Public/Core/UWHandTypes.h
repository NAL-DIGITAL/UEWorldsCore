// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWHandTypes.generated.h"

/** Which hand (for dual-hand input) */
UENUM(BlueprintType)
enum class EUWHand : uint8
{
	Left,
	Right
};

/** Input mode that produced the hand state */
UENUM(BlueprintType)
enum class EUWHandMode : uint8
{
	Desktop		UMETA(DisplayName = "Desktop (Mouse)"),
	VR			UMETA(DisplayName = "VR Controller"),
	AI			UMETA(DisplayName = "AI Controlled")
};

/**
 * Snapshot of a single hand's state.
 * Produced by IUWHandProvider, consumed by LGUI raycaster, VRExpansion grip bridge, etc.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWHandState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "UW|Hand")
	EUWHand Hand = EUWHand::Right;

	/** World-space transform of the hand (wrist/controller) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Hand")
	FTransform HandTransform = FTransform::Identity;

	/** Ray origin for pointer interaction (fingertip or controller tip) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Hand")
	FVector PointerOrigin = FVector::ZeroVector;

	/** Ray direction for pointer interaction */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Hand")
	FVector PointerDirection = FVector::ForwardVector;

	/** Grip button held (mouse right-click in Desktop, grip trigger in VR) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Hand")
	bool bGripPressed = false;

	/** Trigger/select pressed (mouse left-click in Desktop, trigger in VR) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Hand")
	bool bTriggerPressed = false;

	/** Analog grip axis [0..1] */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Hand")
	float GripAxis = 0.0f;

	/** Analog trigger axis [0..1] */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Hand")
	float TriggerAxis = 0.0f;

	/** True if hand position is valid (mouse on screen / controller tracked) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Hand")
	bool bIsTracking = false;
};
