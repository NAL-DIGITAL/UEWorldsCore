// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "UWFogOfWarTypes.generated.h"

/**
 * UWFogOfWarTypes — shared data types for the Fog of War subsystem.
 *
 * Visibility model is three-state per cell:
 *   - Unexplored: never seen, fully obscured (black).
 *   - Explored:   seen at some point in the past, terrain visible but units/enemies hidden.
 *   - Visible:    currently within sight radius of a friendly revealer.
 */

UENUM(BlueprintType)
enum class EUWFogVisibility : uint8
{
	/** Cell has never been seen by this team. */
	Unexplored = 0 UMETA(DisplayName = "Unexplored"),
	/** Cell was previously seen but no revealer currently illuminates it. */
	Explored   = 1 UMETA(DisplayName = "Explored"),
	/** Cell is currently within sight of a revealer. */
	Visible    = 2 UMETA(DisplayName = "Visible")
};

/**
 * Single fog cell state. Packed as a uint8 so visibility maps can be stored
 * compactly in a TArray<uint8> sized WidthCells * HeightCells.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWFogCell
{
	GENERATED_BODY()

	/** EUWFogVisibility value (0=Unexplored, 1=Explored, 2=Visible). */
	UPROPERTY(BlueprintReadOnly, Category = "UW FogOfWar")
	uint8 VisibilityLevel = 0;

	FUWFogCell() = default;
	explicit FUWFogCell(uint8 InLevel) : VisibilityLevel(InLevel) {}

	EUWFogVisibility GetVisibility() const { return static_cast<EUWFogVisibility>(VisibilityLevel); }
	void SetVisibility(EUWFogVisibility V) { VisibilityLevel = static_cast<uint8>(V); }
};

/**
 * A registered revealer — an entity (unit, building, scout pulse, etc.) that
 * clears fog within a radius for its team.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWFogRevealer
{
	GENERATED_BODY()

	/** Actor providing the reveal. Weak so that destroying the actor removes
	 *  the revealer automatically on the next tick without dangling pointers. */
	UPROPERTY()
	TWeakObjectPtr<AActor> RevealerActor;

	/** Reveal radius in world units (cm). */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "UW FogOfWar")
	float Radius = 1500.0f;

	/** Team this revealer reveals for. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "UW FogOfWar")
	int32 TeamID = 0;

	/** If true, cells revealed by this stay Explored forever (e.g. map ping). */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "UW FogOfWar")
	bool bRevealsForever = false;

	/** If true, this revealer marks terrain explored (Visible→Explored fallback).
	 *  If false, this revealer ONLY contributes to Visible state; when it leaves
	 *  the cell drops straight back to its prior state. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "UW FogOfWar")
	bool bRevealsTerrain = true;

	FUWFogRevealer() = default;

	FUWFogRevealer(AActor* InActor, float InRadius, int32 InTeam,
				   bool bInRevealsForever = false, bool bInRevealsTerrain = true)
		: RevealerActor(InActor)
		, Radius(InRadius)
		, TeamID(InTeam)
		, bRevealsForever(bInRevealsForever)
		, bRevealsTerrain(bInRevealsTerrain)
	{}

	bool IsValid() const { return RevealerActor.IsValid(); }
};
