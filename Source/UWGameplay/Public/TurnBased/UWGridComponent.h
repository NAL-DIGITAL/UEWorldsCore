// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWTurnTypes.h"
#include "UWGridComponent.generated.h"

/**
 * UWGridComponent — 2D grid overlay for 3D surfaces.
 *
 * Attach to a floor/table/board actor to create a game grid.
 * Provides cell management, occupancy tracking, adjacency queries,
 * and A* pathfinding for turn-based games.
 *
 * Grid origin is the owner actor's location (bottom-left corner).
 * Cells are indexed row-major: index = Row * Columns + Column.
 * Row increases along the actor's forward vector (X), Column along right (Y).
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWGridComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWGridComponent();

	// ========== Configuration ==========

	/** Number of rows in the grid. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Grid", meta = (ClampMin = "1", ClampMax = "256"))
	int32 Rows = 8;

	/** Number of columns in the grid. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Grid", meta = (ClampMin = "1", ClampMax = "256"))
	int32 Columns = 8;

	/** World-space size of each cell in units. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Grid", meta = (ClampMin = "1.0"))
	float CellSize = 100.f;

	/** If true, draws debug lines for the grid in-game. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Grid|Debug")
	bool bDrawDebugGrid = false;

	// ========== Initialization ==========

	/** Create or recreate the cell array based on current Rows/Columns. Clears all occupants. */
	UFUNCTION(BlueprintCallable, Category = "UW|Grid")
	void InitializeGrid();

	// ========== Coordinate Conversion ==========

	/** Convert a world-space position to grid cell coordinates. Returns (-1,-1) if outside grid. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Grid")
	FIntPoint WorldToCell(FVector WorldPos) const;

	/** Convert grid cell coordinates to the world-space center of that cell. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Grid")
	FVector CellToWorld(FIntPoint Cell) const;

	// ========== Cell Access ==========

	/** Get a copy of the cell data at (Row, Col). Returns a default cell if out of bounds. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Grid")
	FUWGridCell GetCell(int32 Row, int32 Col) const;

	/** Set the occupying actor for a cell. */
	UFUNCTION(BlueprintCallable, Category = "UW|Grid")
	void SetCellOccupant(FIntPoint Cell, AActor* Actor);

	/** Clear the occupant from a cell. */
	UFUNCTION(BlueprintCallable, Category = "UW|Grid")
	void ClearCell(FIntPoint Cell);

	/** Check if a cell has an occupant. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Grid")
	bool IsCellOccupied(FIntPoint Cell) const;

	/** Check if a cell is blocked (impassable). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Grid")
	bool IsCellBlocked(FIntPoint Cell) const;

	/** Get the occupying actor at a cell (null if empty). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Grid")
	AActor* GetOccupant(FIntPoint Cell) const;

	/** Move an occupant from one cell to another. Returns false if target is occupied or blocked. */
	UFUNCTION(BlueprintCallable, Category = "UW|Grid")
	bool MoveOccupant(FIntPoint From, FIntPoint To);

	/** Set the terrain type for a cell. */
	UFUNCTION(BlueprintCallable, Category = "UW|Grid")
	void SetCellType(FIntPoint Cell, FName Type);

	/** Clear all occupants from the entire grid. */
	UFUNCTION(BlueprintCallable, Category = "UW|Grid")
	void ClearAllOccupants();

	// ========== Queries ==========

	/** Get adjacent cell coordinates (4-directional, or 8 if bIncludeDiagonals). Only valid cells returned. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Grid")
	TArray<FIntPoint> GetAdjacentCells(FIntPoint Cell, bool bIncludeDiagonals = false) const;

	/** Get all cells within Manhattan distance of Center. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Grid")
	TArray<FIntPoint> GetCellsInRange(FIntPoint Center, int32 Range) const;

	/** Get all occupied cells. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Grid")
	TArray<FIntPoint> GetAllOccupiedCells() const;

	/** Get all cells matching a terrain type. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Grid")
	TArray<FIntPoint> GetCellsOfType(FName Type) const;

	// ========== Pathfinding ==========

	/**
	 * A* pathfinding from Start to End.
	 * Avoids blocked cells. Optionally avoids occupied cells.
	 * Uses Manhattan distance heuristic.
	 * Returns empty array if no path exists or coordinates are invalid.
	 *
	 * @param Start             Starting cell.
	 * @param End               Destination cell.
	 * @param bAvoidOccupied    If true, treats occupied cells as impassable (except Start and End).
	 * @param bAllowDiagonals   If true, allows 8-directional movement.
	 * @return Ordered array of cells from Start to End (inclusive).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Grid")
	TArray<FIntPoint> FindPath(FIntPoint Start, FIntPoint End, bool bAvoidOccupied = true, bool bAllowDiagonals = false) const;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Row-major cell storage. Index = Row * Columns + Column. */
	UPROPERTY()
	TArray<FUWGridCell> Cells;

	/** Check if a cell coordinate is within bounds. */
	bool IsValidCell(FIntPoint Cell) const;

	/** Get the flat index for a cell. Returns -1 if out of bounds. */
	int32 CellIndex(FIntPoint Cell) const;

	/** Get the flat index for row/col. Returns -1 if out of bounds. */
	int32 CellIndex(int32 Row, int32 Col) const;

	/** Draw debug visualization of the grid. */
	void DrawDebugVisualization() const;
};
