// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FogOfWar/UWFogOfWarTypes.h"
#include "UWFogOfWarSubsystem.generated.h"

class UTexture2D;

/** Fired when a cell's visibility level changes for a given team. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(
	FUWOnFogVisibilityChanged,
	int32, TeamID,
	FIntPoint, Cell,
	EUWFogVisibility, OldLevel,
	EUWFogVisibility, NewLevel);

/**
 * UWFogOfWarSubsystem — RTS / stealth style fog of war.
 *
 * - World is sliced into a uniform grid of CellSize cm cells covering WorldSize.
 * - Each team has its own visibility map (TArray<uint8>, one byte per cell).
 * - Revealers (units, towers, scouts) reveal cells inside Radius each TickFog().
 * - Visible cells downgrade to Explored once no revealer covers them.
 * - Visibility textures (R8) can be allocated lazily for minimap / shader use.
 *
 * Replication strategy:
 *   - Server runs authoritative TickFog and broadcasts revealer state.
 *   - Client subsystems can run TickFog locally using replicated revealers
 *     (single-player or LAN — clients trust server). This avoids per-cell
 *     replication cost.
 */
UCLASS()
class UWGAMEPLAY_API UUWFogOfWarSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	UUWFogOfWarSubsystem();

	// ========== Subsystem Lifecycle ==========

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** Convenience accessor. */
	UFUNCTION(BlueprintCallable, Category = "UW FogOfWar", meta = (WorldContext = "WorldContext"))
	static UUWFogOfWarSubsystem* Get(const UObject* WorldContext);

	// ========== Configuration ==========

	/** Size of the playable area in world units (XY plane). Origin is centered. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FogOfWar|Grid")
	FVector2D WorldSize = FVector2D(50000.0, 50000.0);

	/** World position of the bottom-left corner of the grid (XY). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FogOfWar|Grid")
	FVector2D WorldOrigin = FVector2D(-25000.0, -25000.0);

	/** Side length of one cell in world units. Smaller = higher resolution = more memory. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FogOfWar|Grid", meta = (ClampMin = "16.0"))
	float CellSize = 100.0f;

	/** Update interval (seconds). 0 = every frame (Tick). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW FogOfWar|Performance", meta = (ClampMin = "0.0"))
	float UpdateInterval = 0.1f;

	/** Allow Visible cells to downgrade to Explored when no revealer covers them. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW FogOfWar|Behavior")
	bool bAllowVisibleToExploredDowngrade = true;

	/** Configure or reconfigure grid parameters. Clears any existing visibility data. */
	UFUNCTION(BlueprintCallable, Category = "UW FogOfWar|Grid")
	void ConfigureGrid(FVector2D InWorldSize, FVector2D InWorldOrigin, float InCellSize);

	/** Grid resolution: number of cells along X. */
	UFUNCTION(BlueprintPure, Category = "UW FogOfWar|Grid")
	int32 GetWidthCells() const { return WidthCells; }

	/** Grid resolution: number of cells along Y. */
	UFUNCTION(BlueprintPure, Category = "UW FogOfWar|Grid")
	int32 GetHeightCells() const { return HeightCells; }

	// ========== Revealer API ==========

	/** Register a revealer. Returns an opaque handle (>0) for later unregister; 0 = failure. */
	UFUNCTION(BlueprintCallable, Category = "UW FogOfWar|Revealers")
	int32 RegisterRevealer(const FUWFogRevealer& Revealer);

	/** Unregister all revealers owned by an actor. */
	UFUNCTION(BlueprintCallable, Category = "UW FogOfWar|Revealers")
	void UnregisterRevealer(AActor* RevealerActor);

	/** Unregister a specific revealer by handle. */
	UFUNCTION(BlueprintCallable, Category = "UW FogOfWar|Revealers")
	void UnregisterRevealerByHandle(int32 Handle);

	/** Update an existing revealer's radius / team. Returns false if handle unknown. */
	UFUNCTION(BlueprintCallable, Category = "UW FogOfWar|Revealers")
	bool UpdateRevealer(int32 Handle, float NewRadius, int32 NewTeamID);

	/** Number of revealers currently registered. */
	UFUNCTION(BlueprintPure, Category = "UW FogOfWar|Revealers")
	int32 GetRevealerCount() const { return Revealers.Num(); }

	// ========== Queries ==========

	/** Get visibility level at a world position for a given team. */
	UFUNCTION(BlueprintPure, Category = "UW FogOfWar|Query")
	EUWFogVisibility GetVisibilityAt(FVector WorldPos, int32 TeamID) const;

	/** Convenience: is this world position currently Visible to TeamID? */
	UFUNCTION(BlueprintPure, Category = "UW FogOfWar|Query")
	bool IsVisible(FVector WorldPos, int32 TeamID) const;

	/** Is this actor's current location Visible to TeamID? */
	UFUNCTION(BlueprintPure, Category = "UW FogOfWar|Query")
	bool IsActorVisibleToTeam(AActor* Actor, int32 TeamID) const;

	/** Has this cell ever been seen by TeamID (Explored or Visible)? */
	UFUNCTION(BlueprintPure, Category = "UW FogOfWar|Query")
	bool IsExplored(FVector WorldPos, int32 TeamID) const;

	/** Convert a world position to a cell index. Returns false if out of bounds. */
	UFUNCTION(BlueprintPure, Category = "UW FogOfWar|Query")
	bool WorldToCell(FVector WorldPos, FIntPoint& OutCell) const;

	/** Convert a cell index to its world-space center. */
	UFUNCTION(BlueprintPure, Category = "UW FogOfWar|Query")
	FVector CellToWorld(FIntPoint Cell) const;

	// ========== Texture Output ==========

	/** Get (or lazily create) a CPU-readable visibility texture for TeamID.
	 *  Format: PF_G8, dimensions = WidthCells * HeightCells, pixel value 0/128/255 = Unexplored/Explored/Visible. */
	UFUNCTION(BlueprintCallable, Category = "UW FogOfWar|Texture")
	UTexture2D* GetVisibilityTexture(int32 TeamID);

	// ========== Maintenance ==========

	/** Clear a team's visibility map (everything back to Unexplored). */
	UFUNCTION(BlueprintCallable, Category = "UW FogOfWar|Maintenance")
	void ClearTeamVisibility(int32 TeamID);

	/** Reveal an entire team's map (everything becomes Visible). Useful for spectator / replay. */
	UFUNCTION(BlueprintCallable, Category = "UW FogOfWar|Maintenance")
	void RevealAll(int32 TeamID);

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW FogOfWar|Events")
	FUWOnFogVisibilityChanged OnVisibilityChanged;

private:
	// ─── Grid state ──────────────────────────────────────────────────────
	int32 WidthCells = 0;
	int32 HeightCells = 0;

	/** Per-team visibility maps. Inner array sized WidthCells * HeightCells.
	 *  Each entry is an EUWFogVisibility cast to uint8. */
	TMap<int32, TArray<uint8>> VisibilityMaps;

	/** Lazily-allocated visibility textures keyed by team. */
	UPROPERTY()
	TMap<int32, TObjectPtr<UTexture2D>> VisibilityTextures;

	/** Marks textures that need a CPU→GPU upload on next tick. */
	TSet<int32> DirtyTextureTeams;

	// ─── Revealers ───────────────────────────────────────────────────────
	struct FRegisteredRevealer
	{
		int32 Handle = 0;
		FUWFogRevealer Data;
	};

	TArray<FRegisteredRevealer> Revealers;
	int32 NextRevealerHandle = 1;

	// ─── Tick state ──────────────────────────────────────────────────────
	float TimeSinceLastUpdate = 0.0f;

	/** Scratch buffer reused across teams during TickFog (per-cell "covered this frame" mask). */
	TArray<uint8> CoverageScratch;

	// ─── Helpers ─────────────────────────────────────────────────────────

	/** Calculate WidthCells/HeightCells from current grid config. */
	void RecomputeGridDimensions();

	/** Ensure a visibility map exists for TeamID, allocating zeroed if not. */
	TArray<uint8>& GetOrCreateMap(int32 TeamID);

	/** Re-evaluate every cell's state for every team given current revealers. */
	void TickFog(float DeltaTime);

	/** Inner: process one team's map for this frame. */
	void TickFogForTeam(int32 TeamID, TArray<uint8>& Map);

	/** Mark cells inside Radius of (CenterX,CenterY) world units in CoverageScratch.
	 *  Also writes Visible (and optionally Explored) into Map and fires delegates. */
	void ApplyRevealer(const FUWFogRevealer& Rev, TArray<uint8>& Map);

	/** Upload modified visibility maps to their textures. */
	void RefreshDirtyTextures();

	/** Linear index helper. */
	FORCEINLINE int32 CellIndex(int32 X, int32 Y) const { return Y * WidthCells + X; }
};
