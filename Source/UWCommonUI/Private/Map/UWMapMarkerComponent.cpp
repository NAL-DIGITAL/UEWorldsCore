// Copyright NALWorlds Team. All Rights Reserved.

#include "Map/UWMapMarkerComponent.h"
#include "Map/UWMapSubsystem.h"
#include "UWCommonUI.h"

UUWMapMarkerComponent::UUWMapMarkerComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	bAutoActivate = true;
}

// ============================================================================
// Lifecycle
// ============================================================================

void UUWMapMarkerComponent::BeginPlay()
{
	Super::BeginPlay();

	if (bAutoRegister)
	{
		RegisterMarker();
	}
}

void UUWMapMarkerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnregisterMarker();

	Super::EndPlay(EndPlayReason);
}

// ============================================================================
// Marker Data
// ============================================================================

FUWMapMarker UUWMapMarkerComponent::GetMarkerData() const
{
	FUWMapMarker Marker;
	Marker.MarkerType = MarkerType;
	Marker.DisplayName = MarkerName;
	Marker.Icon = MarkerIcon;
	Marker.Color = MarkerColor;
	Marker.Visibility = Visibility;
	Marker.VisibleRange = VisibleRange;
	Marker.bTrackRotation = bTrackRotation;
	Marker.bPersistent = bPersistent;
	Marker.CustomTags = CustomTags;

	// Set the owning actor as the tracked actor so the subsystem auto-updates position
	if (AActor* Owner = GetOwner())
	{
		Marker.TrackedActor = Owner;
		Marker.WorldLocation = Owner->GetActorLocation();
		Marker.WorldRotation = Owner->GetActorRotation();
	}

	return Marker;
}

// ============================================================================
// Registration
// ============================================================================

void UUWMapMarkerComponent::RegisterMarker()
{
	if (bIsRegistered)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	UUWMapSubsystem* MapSubsystem = World->GetSubsystem<UUWMapSubsystem>();
	if (!MapSubsystem)
	{
		UE_LOG(LogUWCommonUI, Warning, TEXT("UWMapMarkerComponent on %s: UWMapSubsystem not available."),
		       *GetOwner()->GetName());
		return;
	}

	// Build the full marker with TrackedActor set — AddMarker auto-registers
	// the actor in the tracked actors map so position updates happen each tick.
	FUWMapMarker Marker = GetMarkerData();
	MarkerID = MapSubsystem->AddMarker(Marker);
	bIsRegistered = true;

	UE_LOG(LogUWCommonUI, Verbose, TEXT("UWMapMarkerComponent registered marker %s for %s"),
	       *MarkerID.ToString(), *GetOwner()->GetName());
}

void UUWMapMarkerComponent::UnregisterMarker()
{
	if (!bIsRegistered)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		bIsRegistered = false;
		return;
	}

	UUWMapSubsystem* MapSubsystem = World->GetSubsystem<UUWMapSubsystem>();
	if (MapSubsystem)
	{
		// Unregister tracked actor (this also removes the marker)
		if (AActor* Owner = GetOwner())
		{
			MapSubsystem->UnregisterTrackedActor(Owner);
		}
		else
		{
			// Owner already gone, remove marker directly
			MapSubsystem->RemoveMarker(MarkerID);
		}
	}

	MarkerID.Invalidate();
	bIsRegistered = false;
}

bool UUWMapMarkerComponent::IsRegistered() const
{
	return bIsRegistered && MarkerID.IsValid();
}
