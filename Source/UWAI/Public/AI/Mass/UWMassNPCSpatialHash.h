// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "MassEntityTypes.h"

/**
 * FUWMassNPCSpatialHash — grid-based spatial hash for Boids neighbor queries.
 *
 * Rebuilt every frame by the flock processor. Provides O(1) cell lookup
 * for neighbor queries within a configurable radius.
 */
class UWAI_API FUWMassNPCSpatialHash
{
public:
	void Initialize(float InCellSize = 500.0f);
	void Clear();

	/** Insert an entity at a world position */
	void Insert(FMassEntityHandle Entity, const FVector& Location);

	/** Query all entities within Radius of Location */
	void QueryNeighbors(const FVector& Location, float Radius,
	                    TArray<FMassEntityHandle>& OutNeighbors) const;

	/** Query entities with their locations (for Boids separation/cohesion) */
	void QueryNeighborsWithLocations(const FVector& Location, float Radius,
	                                  TArray<TPair<FMassEntityHandle, FVector>>& OutResults) const;

	/** Get the number of inserted entities */
	int32 Num() const { return EntityCount; }

private:
	float CellSize = 500.0f;

	struct FCellEntry
	{
		FMassEntityHandle Entity;
		FVector Location;
	};

	TMap<FIntVector, TArray<FCellEntry>> Grid;
	int32 EntityCount = 0;

	static FIntVector LocationToCell(const FVector& Location, float InCellSize);
};
