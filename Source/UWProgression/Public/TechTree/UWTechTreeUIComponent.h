// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TechTree/UWTechTreeTypes.h"
#include "UWTechTreeUIComponent.generated.h"

class UUWTechTreeAsset;
class UUWTechTreeSubsystem;

/**
 * UUWTechTreeUIComponent — helper component for UI widgets that render the
 * research graph. Attaches to any actor that owns a tech tree view (typically
 * the HUD widget owner or a hub-area actor).
 *
 * Provides:
 *   - Depth-based 2D layout (TMap<FName, FVector2D>) usable by UMG canvas
 *     widgets or custom 2D draws.
 *   - Status-based colour lookups, ready to bind to Material parameters or
 *     border tints.
 *
 * The component does NOT render anything by itself — it produces data the
 * UMG layer consumes.
 */
UCLASS(ClassGroup = (UEWorlds), meta = (BlueprintSpawnableComponent))
class UWPROGRESSION_API UUWTechTreeUIComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWTechTreeUIComponent();

	// ===== Layout configuration =====

	/** Horizontal spacing between sibling nodes within a depth row. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|UI", meta = (ClampMin = "10.0"))
	float HorizontalSpacing = 220.0f;

	/** Vertical spacing between depth rows. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|UI", meta = (ClampMin = "10.0"))
	float VerticalSpacing = 160.0f;

	/** Root nodes (no prereqs) are placed in row 0; depth = longest-prereq-chain length. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|UI")
	FVector2D Origin = FVector2D::ZeroVector;

	// ===== Colours =====

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|UI|Colour")
	FLinearColor ColorLocked     = FLinearColor(0.15f, 0.15f, 0.15f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|UI|Colour")
	FLinearColor ColorAvailable  = FLinearColor(0.30f, 0.55f, 1.00f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|UI|Colour")
	FLinearColor ColorInProgress = FLinearColor(1.00f, 0.80f, 0.20f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|UI|Colour")
	FLinearColor ColorResearched = FLinearColor(0.20f, 0.85f, 0.30f, 1.0f);

	// ===== API =====

	/**
	 * Computes per-node 2D coordinates using a depth-bucketed layout:
	 *   1. depth(N) = max(depth(prereq)) + 1, depth(root) = 0
	 *   2. Within a depth row, nodes are placed left-to-right in tree-asset
	 *      authoring order to give designers control.
	 *
	 * Returns empty map if no tree is loaded on the subsystem.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|TechTree|UI")
	TMap<FName, FVector2D> CalculateNodeLayout() const;

	/** Maps EUWTechNodeStatus → configured colour. */
	UFUNCTION(BlueprintPure, Category = "UW|TechTree|UI")
	FLinearColor GetNodeColorByStatus(EUWTechNodeStatus Status) const;

	/** Convenience: depth (0-based) of a node, or -1 if unknown. */
	UFUNCTION(BlueprintPure, Category = "UW|TechTree|UI")
	int32 GetNodeDepth(FName NodeID) const;

private:
	/** Resolves the GameInstance subsystem owning the active tree, or nullptr. */
	UUWTechTreeSubsystem* GetSubsystem() const;

	/** Build a depth map keyed by NodeID. */
	void BuildDepthMap(const UUWTechTreeAsset& Tree, TMap<FName, int32>& OutDepth) const;
};
