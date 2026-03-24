// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Map/UWMapTypes.h"
#include "UWMapSubsystem.generated.h"

class APlayerController;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnMarkerAdded, const FUWMapMarker&, Marker);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnMarkerRemoved, FGuid, MarkerID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnMarkerUpdated, FGuid, MarkerID, const FUWMapMarker&, Marker);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnWaypointSet, APlayerController*, Player, FVector, Location);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnWaypointCleared, APlayerController*, Player);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnAreaDiscovered, FVector, Center, float, Radius);

/**
 * UUWMapSubsystem — central data layer for map markers, minimap, fog-of-war, and POI tracking.
 *
 * This subsystem manages the data model only. Actual rendering is handled by Blueprint widgets
 * that read from this subsystem via delegates and query functions.
 *
 * Usage:
 *   UUWMapSubsystem* MapSS = UUWMapSubsystem::Get(GetWorld());
 *   FUWMapMarker Marker;
 *   Marker.MarkerType = EUWMarkerType::Objective;
 *   Marker.DisplayName = NSLOCTEXT("Game", "Obj1", "Capture Point A");
 *   Marker.WorldLocation = FVector(1000, 2000, 0);
 *   FGuid ID = MapSS->AddMarker(Marker);
 */
UCLASS()
class UWCOMMONUI_API UUWMapSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	// ========== Lifecycle ==========

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// ========== Static Accessor ==========

	/** Convenience accessor — returns nullptr if the world has no subsystem. */
	UFUNCTION(BlueprintPure, Category = "UW Map", meta = (WorldContext = "WorldContextObject"))
	static UUWMapSubsystem* Get(const UObject* WorldContextObject);

	// ========== Marker Management ==========

	/** Add a new marker. Returns the assigned MarkerID. */
	UFUNCTION(BlueprintCallable, Category = "UW Map|Markers")
	FGuid AddMarker(const FUWMapMarker& Marker);

	/** Remove a marker by its ID. Returns true if found and removed. */
	UFUNCTION(BlueprintCallable, Category = "UW Map|Markers")
	bool RemoveMarker(FGuid MarkerID);

	/** Update the world location of an existing marker. */
	UFUNCTION(BlueprintCallable, Category = "UW Map|Markers")
	bool UpdateMarkerLocation(FGuid MarkerID, FVector NewLocation);

	/** Get a pointer to a marker by ID. Returns nullptr if not found. */
	UFUNCTION(BlueprintPure, Category = "UW Map|Markers")
	FUWMapMarker GetMarker(FGuid MarkerID, bool& bFound) const;

	/** Get all registered markers. */
	UFUNCTION(BlueprintPure, Category = "UW Map|Markers")
	TArray<FUWMapMarker> GetAllMarkers() const;

	/** Get all markers within a radius of a world-space point. */
	UFUNCTION(BlueprintPure, Category = "UW Map|Markers")
	TArray<FUWMapMarker> GetMarkersInRadius(FVector Center, float Radius) const;

	/** Get all markers of a specific type. */
	UFUNCTION(BlueprintPure, Category = "UW Map|Markers")
	TArray<FUWMapMarker> GetMarkersByType(EUWMarkerType MarkerType) const;

	/** Remove all markers. */
	UFUNCTION(BlueprintCallable, Category = "UW Map|Markers")
	void ClearAllMarkers();

	// ========== Player Waypoints ==========

	/** Set a personal waypoint for a player. Replaces any existing waypoint. */
	UFUNCTION(BlueprintCallable, Category = "UW Map|Waypoints")
	void SetPlayerWaypoint(APlayerController* Player, FVector Location);

	/** Clear a player's personal waypoint. */
	UFUNCTION(BlueprintCallable, Category = "UW Map|Waypoints")
	void ClearPlayerWaypoint(APlayerController* Player);

	/** Get a player's current waypoint location. Returns false if no waypoint is set. */
	UFUNCTION(BlueprintPure, Category = "UW Map|Waypoints")
	bool GetPlayerWaypoint(APlayerController* Player, FVector& OutLocation) const;

	// ========== Fog of War / Discovery ==========

	/** Enable or disable fog-of-war discovery tracking. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Discovery")
	bool bEnableFogOfWar = false;

	/** Mark an area as discovered for a player. No-op if fog of war is disabled. */
	UFUNCTION(BlueprintCallable, Category = "UW Map|Discovery")
	void DiscoverArea(FVector Center, float Radius, APlayerController* Player);

	/** Check whether a world location has been discovered by a player. Always true if fog-of-war is disabled. */
	UFUNCTION(BlueprintPure, Category = "UW Map|Discovery")
	bool IsAreaDiscovered(FVector Location, APlayerController* Player) const;

	/** Clear all discovered areas for a player. */
	UFUNCTION(BlueprintCallable, Category = "UW Map|Discovery")
	void ClearDiscoveredAreas(APlayerController* Player);

	// ========== Actor Tracking ==========

	/** Register an actor to be automatically tracked as a map marker. Returns the created marker's ID. */
	UFUNCTION(BlueprintCallable, Category = "UW Map|Tracking")
	FGuid RegisterTrackedActor(AActor* Actor, EUWMarkerType MarkerType, FText Name);

	/** Unregister a tracked actor and remove its marker. */
	UFUNCTION(BlueprintCallable, Category = "UW Map|Tracking")
	void UnregisterTrackedActor(AActor* Actor);

	/** Check if an actor is currently being tracked. */
	UFUNCTION(BlueprintPure, Category = "UW Map|Tracking")
	bool IsActorTracked(AActor* Actor) const;

	// ========== Minimap Config ==========

	/** Get the current minimap configuration. */
	UFUNCTION(BlueprintPure, Category = "UW Map|Minimap")
	FUWMinimapConfig GetMinimapConfig() const;

	/** Set the full minimap configuration. */
	UFUNCTION(BlueprintCallable, Category = "UW Map|Minimap")
	void SetMinimapConfig(const FUWMinimapConfig& NewConfig);

	/** Set the minimap zoom level (clamped to MinZoom..MaxZoom). */
	UFUNCTION(BlueprintCallable, Category = "UW Map|Minimap")
	void SetMinimapZoom(float NewZoom);

	// ========== Visibility Query ==========

	/** Get all markers visible to a specific player at their current location.
	 *  Respects Visibility mode, range, and fog-of-war. */
	UFUNCTION(BlueprintPure, Category = "UW Map|Query")
	TArray<FUWMapMarker> GetVisibleMarkers(APlayerController* Player) const;

	// ========== Delegates ==========

	/** Broadcast when a new marker is added. */
	UPROPERTY(BlueprintAssignable, Category = "UW Map|Events")
	FUWOnMarkerAdded OnMarkerAdded;

	/** Broadcast when a marker is removed. */
	UPROPERTY(BlueprintAssignable, Category = "UW Map|Events")
	FUWOnMarkerRemoved OnMarkerRemoved;

	/** Broadcast when a marker's location or data is updated. */
	UPROPERTY(BlueprintAssignable, Category = "UW Map|Events")
	FUWOnMarkerUpdated OnMarkerUpdated;

	/** Broadcast when a player sets a waypoint. */
	UPROPERTY(BlueprintAssignable, Category = "UW Map|Events")
	FUWOnWaypointSet OnWaypointSet;

	/** Broadcast when a player clears their waypoint. */
	UPROPERTY(BlueprintAssignable, Category = "UW Map|Events")
	FUWOnWaypointCleared OnWaypointCleared;

	/** Broadcast when an area is discovered (fog-of-war). */
	UPROPERTY(BlueprintAssignable, Category = "UW Map|Events")
	FUWOnAreaDiscovered OnAreaDiscovered;

private:

	/** All registered markers indexed by their MarkerID. */
	TMap<FGuid, FUWMapMarker> Markers;

	/** Mapping from tracked actor to its marker ID for fast lookup. */
	TMap<TWeakObjectPtr<AActor>, FGuid> TrackedActors;

	/** Per-player waypoint locations. */
	TMap<TWeakObjectPtr<APlayerController>, FVector> PlayerWaypoints;

	/** Per-player discovered areas (center + radius pairs). */
	struct FDiscoveredArea
	{
		FVector Center;
		float RadiusSq; // Stored squared for fast distance checks
	};
	TMap<TWeakObjectPtr<APlayerController>, TArray<FDiscoveredArea>> DiscoveredAreas;

	/** Minimap display configuration. */
	FUWMinimapConfig MinimapConfig;

	/** Update tracked actor positions. Called from Tick. */
	void UpdateTrackedActors();

	/** Clean up stale weak pointers to destroyed actors. */
	void PurgeInvalidTrackedActors();

	/** Get player pawn location, returns false if player has no valid pawn. */
	static bool GetPlayerLocation(APlayerController* Player, FVector& OutLocation);
};
