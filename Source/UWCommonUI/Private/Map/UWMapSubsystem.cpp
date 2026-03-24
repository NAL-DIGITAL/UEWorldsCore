// Copyright NALWorlds Team. All Rights Reserved.

#include "Map/UWMapSubsystem.h"
#include "UWCommonUI.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

// ============================================================================
// Lifecycle
// ============================================================================

void UUWMapSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	UE_LOG(LogUWCommonUI, Log, TEXT("UWMapSubsystem initialized."));
}

void UUWMapSubsystem::Deinitialize()
{
	const int32 MarkerCount = Markers.Num();

	Markers.Empty();
	TrackedActors.Empty();
	PlayerWaypoints.Empty();
	DiscoveredAreas.Empty();

	UE_LOG(LogUWCommonUI, Log, TEXT("UWMapSubsystem deinitialized — cleared %d markers."), MarkerCount);
	Super::Deinitialize();
}

TStatId UUWMapSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWMapSubsystem, STATGROUP_Tickables);
}

// ============================================================================
// Tick
// ============================================================================

void UUWMapSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UpdateTrackedActors();
}

// ============================================================================
// Static Accessor
// ============================================================================

UUWMapSubsystem* UUWMapSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}

	const UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	return World->GetSubsystem<UUWMapSubsystem>();
}

// ============================================================================
// Marker Management
// ============================================================================

FGuid UUWMapSubsystem::AddMarker(const FUWMapMarker& Marker)
{
	FUWMapMarker NewMarker = Marker;

	// Ensure a valid ID
	if (!NewMarker.MarkerID.IsValid())
	{
		NewMarker.MarkerID = FGuid::NewGuid();
	}

	// If marker has a tracked actor, snapshot its current location and register tracking
	if (NewMarker.TrackedActor.IsValid())
	{
		AActor* Actor = NewMarker.TrackedActor.Get();
		NewMarker.WorldLocation = Actor->GetActorLocation();
		if (NewMarker.bTrackRotation)
		{
			NewMarker.WorldRotation = Actor->GetActorRotation();
		}

		// Auto-register in the tracked actors map so Tick updates its position
		TrackedActors.Add(TWeakObjectPtr<AActor>(Actor), NewMarker.MarkerID);
	}

	const FGuid ID = NewMarker.MarkerID;
	Markers.Add(ID, MoveTemp(NewMarker));

	OnMarkerAdded.Broadcast(Markers[ID]);

	UE_LOG(LogUWCommonUI, Verbose, TEXT("Map marker added: %s [%s]"),
	       *Markers[ID].DisplayName.ToString(),
	       *ID.ToString());

	return ID;
}

bool UUWMapSubsystem::RemoveMarker(FGuid MarkerID)
{
	if (!Markers.Contains(MarkerID))
	{
		return false;
	}

	// Also clean up tracked actor mapping if this marker was tracking one
	const FUWMapMarker& Marker = Markers[MarkerID];
	if (Marker.TrackedActor.IsValid())
	{
		TrackedActors.Remove(Marker.TrackedActor);
	}

	Markers.Remove(MarkerID);
	OnMarkerRemoved.Broadcast(MarkerID);

	UE_LOG(LogUWCommonUI, Verbose, TEXT("Map marker removed: %s"), *MarkerID.ToString());

	return true;
}

bool UUWMapSubsystem::UpdateMarkerLocation(FGuid MarkerID, FVector NewLocation)
{
	FUWMapMarker* Found = Markers.Find(MarkerID);
	if (!Found)
	{
		return false;
	}

	Found->WorldLocation = NewLocation;
	OnMarkerUpdated.Broadcast(MarkerID, *Found);

	return true;
}

FUWMapMarker UUWMapSubsystem::GetMarker(FGuid MarkerID, bool& bFound) const
{
	if (const FUWMapMarker* Found = Markers.Find(MarkerID))
	{
		bFound = true;
		return *Found;
	}

	bFound = false;
	return FUWMapMarker();
}

TArray<FUWMapMarker> UUWMapSubsystem::GetAllMarkers() const
{
	TArray<FUWMapMarker> Result;
	Result.Reserve(Markers.Num());

	for (const auto& Pair : Markers)
	{
		Result.Add(Pair.Value);
	}

	return Result;
}

TArray<FUWMapMarker> UUWMapSubsystem::GetMarkersInRadius(FVector Center, float Radius) const
{
	TArray<FUWMapMarker> Result;
	const float RadiusSq = Radius * Radius;

	for (const auto& Pair : Markers)
	{
		const float DistSq = FVector::DistSquared(Center, Pair.Value.WorldLocation);
		if (DistSq <= RadiusSq)
		{
			Result.Add(Pair.Value);
		}
	}

	return Result;
}

TArray<FUWMapMarker> UUWMapSubsystem::GetMarkersByType(EUWMarkerType MarkerType) const
{
	TArray<FUWMapMarker> Result;

	for (const auto& Pair : Markers)
	{
		if (Pair.Value.MarkerType == MarkerType)
		{
			Result.Add(Pair.Value);
		}
	}

	return Result;
}

void UUWMapSubsystem::ClearAllMarkers()
{
	TArray<FGuid> IDs;
	Markers.GetKeys(IDs);

	for (const FGuid& ID : IDs)
	{
		OnMarkerRemoved.Broadcast(ID);
	}

	Markers.Empty();
	TrackedActors.Empty();

	UE_LOG(LogUWCommonUI, Log, TEXT("All map markers cleared."));
}

// ============================================================================
// Player Waypoints
// ============================================================================

void UUWMapSubsystem::SetPlayerWaypoint(APlayerController* Player, FVector Location)
{
	if (!Player)
	{
		return;
	}

	PlayerWaypoints.Add(TWeakObjectPtr<APlayerController>(Player), Location);
	OnWaypointSet.Broadcast(Player, Location);

	UE_LOG(LogUWCommonUI, Verbose, TEXT("Waypoint set for player %s at %s"),
	       *Player->GetName(), *Location.ToString());
}

void UUWMapSubsystem::ClearPlayerWaypoint(APlayerController* Player)
{
	if (!Player)
	{
		return;
	}

	if (PlayerWaypoints.Remove(TWeakObjectPtr<APlayerController>(Player)) > 0)
	{
		OnWaypointCleared.Broadcast(Player);
	}
}

bool UUWMapSubsystem::GetPlayerWaypoint(APlayerController* Player, FVector& OutLocation) const
{
	if (!Player)
	{
		return false;
	}

	if (const FVector* Found = PlayerWaypoints.Find(TWeakObjectPtr<APlayerController>(Player)))
	{
		OutLocation = *Found;
		return true;
	}

	return false;
}

// ============================================================================
// Fog of War / Discovery
// ============================================================================

void UUWMapSubsystem::DiscoverArea(FVector Center, float Radius, APlayerController* Player)
{
	if (!bEnableFogOfWar || !Player || Radius <= 0.0f)
	{
		return;
	}

	TArray<FDiscoveredArea>& Areas = DiscoveredAreas.FindOrAdd(TWeakObjectPtr<APlayerController>(Player));

	// Check if this area is already substantially covered by an existing discovery
	const float NewRadiusSq = Radius * Radius;
	for (const FDiscoveredArea& Existing : Areas)
	{
		const float DistSq = FVector::DistSquared(Center, Existing.Center);
		// If the new area's center falls within an existing area that is at least as large, skip
		if (DistSq <= Existing.RadiusSq && NewRadiusSq <= Existing.RadiusSq)
		{
			return;
		}
	}

	FDiscoveredArea NewArea;
	NewArea.Center = Center;
	NewArea.RadiusSq = NewRadiusSq;
	Areas.Add(NewArea);

	OnAreaDiscovered.Broadcast(Center, Radius);

	UE_LOG(LogUWCommonUI, Verbose, TEXT("Area discovered at %s (r=%.0f) for %s"),
	       *Center.ToString(), Radius, *Player->GetName());
}

bool UUWMapSubsystem::IsAreaDiscovered(FVector Location, APlayerController* Player) const
{
	if (!bEnableFogOfWar)
	{
		return true; // Everything is visible when fog-of-war is off
	}

	if (!Player)
	{
		return false;
	}

	if (const TArray<FDiscoveredArea>* Areas = DiscoveredAreas.Find(TWeakObjectPtr<APlayerController>(Player)))
	{
		for (const FDiscoveredArea& Area : *Areas)
		{
			const float DistSq = FVector::DistSquared(Location, Area.Center);
			if (DistSq <= Area.RadiusSq)
			{
				return true;
			}
		}
	}

	return false;
}

void UUWMapSubsystem::ClearDiscoveredAreas(APlayerController* Player)
{
	if (Player)
	{
		DiscoveredAreas.Remove(TWeakObjectPtr<APlayerController>(Player));
	}
}

// ============================================================================
// Actor Tracking
// ============================================================================

FGuid UUWMapSubsystem::RegisterTrackedActor(AActor* Actor, EUWMarkerType MarkerType, FText Name)
{
	if (!Actor)
	{
		return FGuid();
	}

	// Avoid double-registration
	if (const FGuid* ExistingID = TrackedActors.Find(TWeakObjectPtr<AActor>(Actor)))
	{
		UE_LOG(LogUWCommonUI, Warning, TEXT("Actor %s is already tracked with marker %s"),
		       *Actor->GetName(), *ExistingID->ToString());
		return *ExistingID;
	}

	FUWMapMarker Marker;
	Marker.MarkerType = MarkerType;
	Marker.DisplayName = Name;
	Marker.WorldLocation = Actor->GetActorLocation();
	Marker.WorldRotation = Actor->GetActorRotation();
	Marker.TrackedActor = Actor;
	Marker.bTrackRotation = (MarkerType == EUWMarkerType::Player
	                         || MarkerType == EUWMarkerType::Teammate
	                         || MarkerType == EUWMarkerType::Enemy);

	// AddMarker auto-registers the actor in TrackedActors when TrackedActor is set
	const FGuid ID = AddMarker(Marker);

	return ID;
}

void UUWMapSubsystem::UnregisterTrackedActor(AActor* Actor)
{
	if (!Actor)
	{
		return;
	}

	FGuid MarkerID;
	if (TrackedActors.RemoveAndCopyValue(TWeakObjectPtr<AActor>(Actor), MarkerID))
	{
		RemoveMarker(MarkerID);
	}
}

bool UUWMapSubsystem::IsActorTracked(AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	return TrackedActors.Contains(TWeakObjectPtr<AActor>(Actor));
}

// ============================================================================
// Minimap Config
// ============================================================================

FUWMinimapConfig UUWMapSubsystem::GetMinimapConfig() const
{
	return MinimapConfig;
}

void UUWMapSubsystem::SetMinimapConfig(const FUWMinimapConfig& NewConfig)
{
	MinimapConfig = NewConfig;

	// Enforce zoom bounds
	MinimapConfig.Zoom = FMath::Clamp(MinimapConfig.Zoom, MinimapConfig.MinZoom, MinimapConfig.MaxZoom);
}

void UUWMapSubsystem::SetMinimapZoom(float NewZoom)
{
	MinimapConfig.Zoom = FMath::Clamp(NewZoom, MinimapConfig.MinZoom, MinimapConfig.MaxZoom);
}

// ============================================================================
// Visibility Query
// ============================================================================

TArray<FUWMapMarker> UUWMapSubsystem::GetVisibleMarkers(APlayerController* Player) const
{
	TArray<FUWMapMarker> Result;

	if (!Player)
	{
		return Result;
	}

	FVector PlayerLocation;
	const bool bHasLocation = GetPlayerLocation(Player, PlayerLocation);

	for (const auto& Pair : Markers)
	{
		const FUWMapMarker& Marker = Pair.Value;

		switch (Marker.Visibility)
		{
		case EUWMarkerVisibility::Always:
			Result.Add(Marker);
			break;

		case EUWMarkerVisibility::InRange:
			if (bHasLocation)
			{
				const float DistSq = FVector::DistSquared(PlayerLocation, Marker.WorldLocation);
				if (DistSq <= (Marker.VisibleRange * Marker.VisibleRange))
				{
					Result.Add(Marker);
				}
			}
			break;

		case EUWMarkerVisibility::Discovered:
			if (IsAreaDiscovered(Marker.WorldLocation, Player))
			{
				Result.Add(Marker);
			}
			break;

		case EUWMarkerVisibility::Never:
			// Intentionally hidden
			break;
		}
	}

	return Result;
}

// ============================================================================
// Internal Helpers
// ============================================================================

void UUWMapSubsystem::UpdateTrackedActors()
{
	bool bHadStaleEntries = false;

	for (auto It = TrackedActors.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid())
		{
			// Actor was destroyed — remove its marker
			if (FUWMapMarker* Marker = Markers.Find(It->Value))
			{
				OnMarkerRemoved.Broadcast(It->Value);
				Markers.Remove(It->Value);
			}
			It.RemoveCurrent();
			bHadStaleEntries = true;
			continue;
		}

		AActor* Actor = It->Key.Get();
		FUWMapMarker* Marker = Markers.Find(It->Value);
		if (!Marker)
		{
			// Marker was removed externally — clean up tracking
			It.RemoveCurrent();
			continue;
		}

		const FVector NewLocation = Actor->GetActorLocation();

		// Only broadcast update if position actually changed (avoid delegate spam)
		const float MoveDeltaSq = FVector::DistSquared(Marker->WorldLocation, NewLocation);
		if (MoveDeltaSq > 1.0f) // ~1 cm threshold
		{
			Marker->WorldLocation = NewLocation;

			if (Marker->bTrackRotation)
			{
				Marker->WorldRotation = Actor->GetActorRotation();
			}

			OnMarkerUpdated.Broadcast(It->Value, *Marker);
		}
		else if (Marker->bTrackRotation)
		{
			// Even if position didn't change, rotation might have
			const FRotator NewRotation = Actor->GetActorRotation();
			if (!Marker->WorldRotation.Equals(NewRotation, 1.0f))
			{
				Marker->WorldRotation = NewRotation;
				OnMarkerUpdated.Broadcast(It->Value, *Marker);
			}
		}
	}

	if (bHadStaleEntries)
	{
		UE_LOG(LogUWCommonUI, Verbose, TEXT("Purged stale tracked actor entries."));
	}
}

void UUWMapSubsystem::PurgeInvalidTrackedActors()
{
	for (auto It = TrackedActors.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid())
		{
			Markers.Remove(It->Value);
			It.RemoveCurrent();
		}
	}
}

bool UUWMapSubsystem::GetPlayerLocation(APlayerController* Player, FVector& OutLocation)
{
	if (!Player)
	{
		return false;
	}

	if (APawn* Pawn = Player->GetPawn())
	{
		OutLocation = Pawn->GetActorLocation();
		return true;
	}

	return false;
}
