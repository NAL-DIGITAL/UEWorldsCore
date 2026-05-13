// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TechTree/UWTechTreeTypes.h"
#include "UWTechTreeAsset.generated.h"

/**
 * UUWTechTreeAsset — UPrimaryDataAsset that defines a full research graph.
 *
 * Authored in the editor; pointed at by UUWTechTreeSubsystem::LoadTree().
 * Validated at PostLoad in editor builds for cycle-freeness — a tech tree
 * with cycles would deadlock the dependency-resolution helpers.
 *
 * The asset is purely static — no runtime state lives here. All progress is
 * stored on the subsystem (FUWTechNodeState).
 */
UCLASS(BlueprintType)
class UWPROGRESSION_API UUWTechTreeAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// ========== Identity ==========

	/** Unique tree ID (e.g. "Civilian", "Military", "Magic"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|TechTree|Identity")
	FName TreeID;

	/** Localized display name for HUD / menus. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|TechTree|Identity")
	FText DisplayName;

	// ========== Graph ==========

	/** All nodes in this tree. NodeIDs must be unique. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|TechTree|Graph")
	TArray<FUWTechNodeData> Nodes;

	// ========== Query Helpers ==========

	/** Returns the node with the given ID (by value). bOutFound=false when missing. */
	UFUNCTION(BlueprintPure, Category = "UW|TechTree|Query")
	FUWTechNodeData FindNodeByID(FName NodeID, bool& bOutFound) const;

	/** Non-Blueprint accessor: returns a pointer into the Nodes array, or nullptr. */
	const FUWTechNodeData* GetNodeByID(FName NodeID) const;

	/** Returns NodeIDs whose Prerequisites array contains ParentID. */
	UFUNCTION(BlueprintPure, Category = "UW|TechTree|Query")
	TArray<FName> GetChildNodes(FName ParentID) const;

	/** Returns true if NodeID exists. */
	UFUNCTION(BlueprintPure, Category = "UW|TechTree|Query")
	bool ContainsNode(FName NodeID) const;

	/** Returns all node IDs (in author order). */
	UFUNCTION(BlueprintPure, Category = "UW|TechTree|Query")
	TArray<FName> GetAllNodeIDs() const;

	// ========== Validation ==========

	/**
	 * Walks the graph and reports the first cycle / missing-prereq / duplicate
	 * detected. Returns true if the graph is a valid DAG with every prereq
	 * present and every NodeID unique.
	 *
	 * Uses iterative DFS with white/gray/black colouring — safe on deep trees,
	 * no recursion stack overflow risk.
	 */
	bool ValidateGraph(FString& OutError) const;

	// ========== UObject ==========

#if WITH_EDITOR
	virtual void PostLoad() override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	// ========== UPrimaryDataAsset ==========

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

private:
	/** Logs the validation error to LogUWProgression. Called from PostLoad/editor. */
	void ValidateAndLog() const;
};
