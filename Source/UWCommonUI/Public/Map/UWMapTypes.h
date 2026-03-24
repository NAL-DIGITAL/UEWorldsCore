// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWMapTypes.generated.h"

/** Type of map marker, determines default icon and behavior. */
UENUM(BlueprintType)
enum class EUWMarkerType : uint8
{
	Player      UMETA(DisplayName = "Player"),
	Teammate    UMETA(DisplayName = "Teammate"),
	Enemy       UMETA(DisplayName = "Enemy"),
	Objective   UMETA(DisplayName = "Objective"),
	POI         UMETA(DisplayName = "Point of Interest"),
	Waypoint    UMETA(DisplayName = "Waypoint"),
	Checkpoint  UMETA(DisplayName = "Checkpoint"),
	Spawn       UMETA(DisplayName = "Spawn"),
	Custom      UMETA(DisplayName = "Custom")
};

/** When a marker should be visible on the map. */
UENUM(BlueprintType)
enum class EUWMarkerVisibility : uint8
{
	Always      UMETA(DisplayName = "Always"),
	InRange     UMETA(DisplayName = "In Range"),
	Discovered  UMETA(DisplayName = "Discovered"),
	Never       UMETA(DisplayName = "Never")
};

/**
 * A single marker on the world map / minimap.
 *
 * Markers can either track a world location statically or follow a tracked actor.
 * Visibility rules allow fog-of-war, range-gated, or always-visible markers.
 */
USTRUCT(BlueprintType)
struct UWCOMMONUI_API FUWMapMarker
{
	GENERATED_BODY()

	/** Unique identifier for this marker. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	FGuid MarkerID;

	/** Type of marker — determines default icon/behavior. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	EUWMarkerType MarkerType = EUWMarkerType::POI;

	/** Display name shown in tooltip or label. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	FText DisplayName;

	/** Optional icon texture (soft ref to avoid hard loading). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	TSoftObjectPtr<UTexture2D> Icon;

	/** Tint color for the marker icon. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	FLinearColor Color = FLinearColor::White;

	/** World-space location of the marker. Auto-updated if TrackedActor is set. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	FVector WorldLocation = FVector::ZeroVector;

	/** World-space rotation of the tracked entity (yaw used for directional indicator). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	FRotator WorldRotation = FRotator::ZeroRotator;

	/** Visibility rule for this marker. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	EUWMarkerVisibility Visibility = EUWMarkerVisibility::Always;

	/** Maximum distance (world units) at which this marker is visible when Visibility == InRange. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker", meta = (ClampMin = "0.0", EditCondition = "Visibility == EUWMarkerVisibility::InRange"))
	float VisibleRange = 5000.0f;

	/** If true, the marker icon rotates to show the tracked actor's facing direction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	bool bTrackRotation = false;

	/** Actor whose location is tracked. If valid, WorldLocation is auto-updated each tick. */
	UPROPERTY(BlueprintReadWrite, Category = "UW Map|Marker")
	TWeakObjectPtr<AActor> TrackedActor;

	/** Additional gameplay tags for filtering markers by game systems. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	FGameplayTagContainer CustomTags;

	/** If true, the marker survives across map loads (stored in subsystem). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	bool bPersistent = false;

	FUWMapMarker()
		: MarkerID(FGuid::NewGuid())
	{
	}
};

/**
 * Configuration for the minimap display.
 *
 * Controls zoom, rotation behavior, grid overlay, and visual style.
 * Typically owned by UUWMapSubsystem and consumed by the minimap widget (BP).
 */
USTRUCT(BlueprintType)
struct UWCOMMONUI_API FUWMinimapConfig
{
	GENERATED_BODY()

	/** Radius of world space visible on the minimap (world units). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Minimap", meta = (ClampMin = "100.0"))
	float MinimapSize = 3000.0f;

	/** If true, the minimap rotates so the player always faces up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Minimap")
	bool bRotateWithPlayer = true;

	/** Current zoom level. 1.0 = default. Higher values zoom in (smaller visible area). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Minimap", meta = (ClampMin = "0.1"))
	float Zoom = 1.0f;

	/** Minimum allowed zoom level. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Minimap", meta = (ClampMin = "0.1"))
	float MinZoom = 0.5f;

	/** Maximum allowed zoom level. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Minimap", meta = (ClampMin = "0.1"))
	float MaxZoom = 3.0f;

	/** Background color for the minimap widget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Minimap")
	FLinearColor BackgroundColor = FLinearColor(0.02f, 0.02f, 0.05f, 0.75f);

	/** Border/frame color for the minimap widget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Minimap")
	FLinearColor BorderColor = FLinearColor(0.3f, 0.3f, 0.35f, 1.0f);

	/** If true, render a grid overlay on the minimap. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Minimap")
	bool bShowGrid = false;

	/** Distance between grid lines in world units (only used when bShowGrid is true). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Minimap", meta = (ClampMin = "10.0", EditCondition = "bShowGrid"))
	float GridSpacing = 500.0f;
};
