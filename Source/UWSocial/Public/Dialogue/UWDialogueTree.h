// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Dialogue/UWDialogueTypes.h"
#include "UWDialogueTree.generated.h"

/**
 * UUWDialogueTree - Data asset defining a branching conversation tree.
 *
 * A tree contains a flat array of FUWDialogueNode entries, linked by FName NodeIDs.
 * The conversation starts from one of the EntryNodeIDs (selected by evaluating conditions)
 * and progresses through nodes based on player responses or auto-advance NextNodeIDs.
 *
 * Design:
 * - Nodes are stored as a flat array and looked up by NodeID for O(1) via cached map.
 * - Multiple entry points allow context-sensitive greetings (e.g., different opening
 *   based on quest state, reputation, time of day).
 * - Cycle-safe: the subsystem tracks visited nodes and breaks infinite loops.
 */
UCLASS(BlueprintType, Blueprintable)
class UWSOCIAL_API UUWDialogueTree : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// ========== Identity ==========

	/** Unique dialogue tree identifier */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Dialogue|Identity")
	FName DialogueID;

	/** Display name (for editor tooling) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Dialogue|Identity")
	FText DisplayName;

	/** Optional description */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Dialogue|Identity", meta = (MultiLine = true))
	FText Description;

	/** Tags for filtering/categorization */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Dialogue|Identity")
	FGameplayTagContainer DialogueTags;

	// ========== Entry Points ==========

	/** Ordered list of candidate entry node IDs.
	 *  First node whose EntryConditions pass is used as the starting node.
	 *  If none pass, the dialogue cannot start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Dialogue|Structure")
	TArray<FName> EntryNodeIDs;

	// ========== Nodes ==========

	/** All dialogue nodes in this tree */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Dialogue|Structure")
	TArray<FUWDialogueNode> Nodes;

	// ========== Configuration ==========

	/** Priority for contextual selection (higher = preferred when multiple trees match).
	 *  Used by UUWDialogueComponent to pick the best dialogue for the situation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Dialogue|Config")
	int32 Priority = 0;

	/** If true, this dialogue tree can only be played once per player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Dialogue|Config")
	bool bOneShot = false;

	/** Cooldown between replays (seconds). 0 = no cooldown (unlimited replays). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Dialogue|Config",
		meta = (EditCondition = "!bOneShot", ClampMin = "0.0"))
	float ReplayCooldown = 0.0f;

	/** Conditions required for this entire tree to be available.
	 *  Evaluated by UUWDialogueComponent when selecting which tree to use. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Dialogue|Config")
	TArray<FUWDialogueCondition> AvailabilityConditions;

	// ========== Functions ==========

	/** Get primary asset ID for asset registry */
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/** Find a node by its ID. Returns nullptr if not found. */
	const FUWDialogueNode* FindNode(FName NodeID) const;

	/** Blueprint-friendly node lookup. Returns true if found. */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue")
	bool FindNodeByID(FName NodeID, FUWDialogueNode& OutNode) const;

	/** Get the first valid entry node for the given context.
	 *  Evaluates EntryConditions on each candidate and returns the first passing node.
	 *  Returns nullptr if no entry node conditions pass. */
	const FUWDialogueNode* FindBestEntryNode(AActor* NPCActor, AActor* PlayerActor, const TSet<FName>& DialogueFlags) const;

	/** Get all nodes in the tree */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue")
	const TArray<FUWDialogueNode>& GetNodes() const { return Nodes; }

	/** Get total node count */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue")
	int32 GetNodeCount() const { return Nodes.Num(); }

	/** Validate tree integrity (no broken links, at least one entry, etc.) */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue")
	bool Validate(TArray<FString>& OutErrors) const;

	/** Tell the tree its Nodes array was changed from code.
	 *
	 *  Lookups validate their own cache, so forgetting this cannot return the WRONG node;
	 *  what it can do is make a node added without changing the array length invisible
	 *  (one removed, one added). A procedural builder should call it once when it is done. */
	UFUNCTION(BlueprintCallable, Category = "UW Dialogue")
	void MarkNodesChanged();

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
	/** Cached map from NodeID to array index for O(1) lookup */
	mutable TMap<FName, int32> NodeIndexCache;
	mutable bool bNodeCacheDirty = true;

	/** Nodes.Num() as it was when the cache was built. A length that no longer matches is
	 *  the cheap half of "has this array been rebuilt behind our back"; the other half is
	 *  checking the node a cache hit points at actually carries the ID asked for. */
	mutable int32 CachedNodeCount = 0;

	/** Rebuild the node index cache */
	void RebuildNodeCache() const;
};
