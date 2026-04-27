// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Mass/UWMassNPCSpatialHash.h"

void FUWMassNPCSpatialHash::Initialize(float InCellSize)
{
	CellSize = FMath::Max(InCellSize, 1.0f);
	Clear();
}

void FUWMassNPCSpatialHash::Clear()
{
	Grid.Reset();
	EntityCount = 0;
}

void FUWMassNPCSpatialHash::Insert(FMassEntityHandle Entity, const FVector& Location)
{
	const FIntVector Cell = LocationToCell(Location, CellSize);
	Grid.FindOrAdd(Cell).Add({Entity, Location});
	++EntityCount;
}

void FUWMassNPCSpatialHash::QueryNeighbors(const FVector& Location, float Radius,
                                            TArray<FMassEntityHandle>& OutNeighbors) const
{
	const float RadiusSq = Radius * Radius;
	const int32 CellRadius = FMath::CeilToInt32(Radius / CellSize);
	const FIntVector CenterCell = LocationToCell(Location, CellSize);

	for (int32 X = -CellRadius; X <= CellRadius; ++X)
	{
		for (int32 Y = -CellRadius; Y <= CellRadius; ++Y)
		{
			for (int32 Z = -CellRadius; Z <= CellRadius; ++Z)
			{
				const FIntVector CheckCell(CenterCell.X + X, CenterCell.Y + Y, CenterCell.Z + Z);
				if (const TArray<FCellEntry>* Entries = Grid.Find(CheckCell))
				{
					for (const FCellEntry& Entry : *Entries)
					{
						if (FVector::DistSquared(Location, Entry.Location) <= RadiusSq)
						{
							OutNeighbors.Add(Entry.Entity);
						}
					}
				}
			}
		}
	}
}

void FUWMassNPCSpatialHash::QueryNeighborsWithLocations(const FVector& Location, float Radius,
                                                          TArray<TPair<FMassEntityHandle, FVector>>& OutResults) const
{
	const float RadiusSq = Radius * Radius;
	const int32 CellRadius = FMath::CeilToInt32(Radius / CellSize);
	const FIntVector CenterCell = LocationToCell(Location, CellSize);

	for (int32 X = -CellRadius; X <= CellRadius; ++X)
	{
		for (int32 Y = -CellRadius; Y <= CellRadius; ++Y)
		{
			for (int32 Z = -CellRadius; Z <= CellRadius; ++Z)
			{
				const FIntVector CheckCell(CenterCell.X + X, CenterCell.Y + Y, CenterCell.Z + Z);
				if (const TArray<FCellEntry>* Entries = Grid.Find(CheckCell))
				{
					for (const FCellEntry& Entry : *Entries)
					{
						if (FVector::DistSquared(Location, Entry.Location) <= RadiusSq)
						{
							OutResults.Emplace(Entry.Entity, Entry.Location);
						}
					}
				}
			}
		}
	}
}

FIntVector FUWMassNPCSpatialHash::LocationToCell(const FVector& Location, float InCellSize)
{
	return FIntVector(
		FMath::FloorToInt32(Location.X / InCellSize),
		FMath::FloorToInt32(Location.Y / InCellSize),
		FMath::FloorToInt32(Location.Z / InCellSize)
	);
}
