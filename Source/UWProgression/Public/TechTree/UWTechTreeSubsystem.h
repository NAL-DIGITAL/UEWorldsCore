// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "TechTree/UWTechTreeTypes.h"
#include "UWTechTreeSubsystem.generated.h"

class UUWTechTreeAsset;

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWTechResearchStarted,
	FName, NodeID);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWTechResearchCompleted,
	FName, NodeID);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWTechResearchCancelled,
	FName, NodeID);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWTechNodeUnlocked,
	FName, NodeID);

/** Progress 0..1 of the currently-active research */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWTechResearchProgress,
	FName, NodeID, float, Progress);

/**
 * UUWTechTreeSubsystem — game-instance-scoped runtime for one or more
 * UUWTechTreeAsset graphs. Drives research timers via FTickableGameObject.
 *
 * Resource deduction / refund is delegated to the economy via the
 * FUWCoreDelegates::OnGivePlayerCurrency hook: the subsystem itself does not
 * link to UWProgression's Economy module to keep TechTree usable without it.
 *
 * Only one research is active at a time. Subclasses can extend MaxConcurrent.
 */
UCLASS()
class UWPROGRESSION_API UUWTechTreeSubsystem
	: public UGameInstanceSubsystem
	, public FTickableGameObject
{
	GENERATED_BODY()

public:
	// ===== UGameInstanceSubsystem =====
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ===== FTickableGameObject =====
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override;
	virtual ETickableTickType GetTickableTickType() const override { return ETickableTickType::Conditional; }

	// ===== Tree Management =====

	/**
	 * Load a tree asset and create a FUWTechNodeState for each node. Idempotent
	 * on the same asset. Returns false if asset is null or validation fails.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|TechTree")
	bool LoadTree(UUWTechTreeAsset* Tree);

	/** Returns the currently loaded tree, or nullptr if none. */
	UFUNCTION(BlueprintPure, Category = "UW|TechTree")
	UUWTechTreeAsset* GetLoadedTree() const { return LoadedTree; }

	// ===== Research Control =====

	/**
	 * Begin researching a node. Validates prerequisites + level + resources,
	 * deducts costs, sets CurrentResearchID, fires OnResearchStarted.
	 *
	 * Player is optional; if non-null the level / currency hooks query it.
	 * Returns false on any precondition failure.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|TechTree")
	bool StartResearch(FName NodeID, AActor* Player);

	/**
	 * Abort the current research. Refunds RefundPct percent of the resource
	 * costs through the same FUWCoreDelegates hook used by StartResearch
	 * (positive amount). Progress is wiped; node returns to Available.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|TechTree")
	void CancelResearch(int32 RefundPct = 50);

	// ===== Queries =====

	/** Snapshot of all node states (deep copy). */
	UFUNCTION(BlueprintPure, Category = "UW|TechTree")
	TArray<FUWTechNodeState> GetAllNodeStates() const { return NodeStates; }

	/** Returns the state for a node, or default-constructed if missing. */
	UFUNCTION(BlueprintPure, Category = "UW|TechTree")
	FUWTechNodeState GetNodeState(FName NodeID) const;

	/** Compute live status from NodeStates + CurrentResearchID. */
	UFUNCTION(BlueprintPure, Category = "UW|TechTree")
	EUWTechNodeStatus GetNodeStatus(FName NodeID) const;

	/** True iff bResearched flag is set for this node. */
	UFUNCTION(BlueprintPure, Category = "UW|TechTree")
	bool IsResearched(FName NodeID) const;

	/** IDs of all nodes whose Available conditions are met right now. */
	UFUNCTION(BlueprintPure, Category = "UW|TechTree")
	TArray<FName> GetAvailableNodes() const;

	/** Returns true iff any researched node lists Tag in its UnlocksTags. */
	UFUNCTION(BlueprintPure, Category = "UW|TechTree")
	bool UnlocksGameplayTag(FName Tag) const;

	/** Currently active research, or NAME_None. */
	UFUNCTION(BlueprintPure, Category = "UW|TechTree")
	FName GetCurrentResearch() const { return CurrentResearchID; }

	/** Progress 0..1 of the active research. 0 if nothing is running. */
	UFUNCTION(BlueprintPure, Category = "UW|TechTree")
	float GetCurrentResearchProgress() const;

	// ===== Save / Load =====

	UFUNCTION(BlueprintCallable, Category = "UW|TechTree|Save")
	FUWTechTreeSaveState SaveState() const;

	UFUNCTION(BlueprintCallable, Category = "UW|TechTree|Save")
	void LoadState(const FUWTechTreeSaveState& InState);

	// ===== Layout / UI helper =====

	/**
	 * Topological sort of the loaded tree. Output is a node-id list with the
	 * property that every node appears after all its prerequisites. Used by
	 * UUWTechTreeUIComponent to assign depth-based 2D positions. Returns an
	 * empty array if no tree is loaded or the graph has a cycle.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|TechTree|UI")
	TArray<FName> TopologicalSort() const;

	// ===== Delegates =====

	UPROPERTY(BlueprintAssignable, Category = "UW|TechTree|Events")
	FUWTechResearchStarted OnResearchStarted;

	UPROPERTY(BlueprintAssignable, Category = "UW|TechTree|Events")
	FUWTechResearchCompleted OnResearchCompleted;

	UPROPERTY(BlueprintAssignable, Category = "UW|TechTree|Events")
	FUWTechResearchCancelled OnResearchCancelled;

	UPROPERTY(BlueprintAssignable, Category = "UW|TechTree|Events")
	FUWTechNodeUnlocked OnNodeUnlocked;

	UPROPERTY(BlueprintAssignable, Category = "UW|TechTree|Events")
	FUWTechResearchProgress OnResearchProgress;

private:
	UPROPERTY()
	TObjectPtr<UUWTechTreeAsset> LoadedTree;

	UPROPERTY()
	TArray<FUWTechNodeState> NodeStates;

	UPROPERTY()
	FName CurrentResearchID;

	/** Cached player from StartResearch — used for refund routing. */
	UPROPERTY()
	TWeakObjectPtr<AActor> ResearchInstigator;

	// ----- Helpers -----

	FUWTechNodeState* FindNodeState(FName NodeID);
	const FUWTechNodeState* FindNodeState(FName NodeID) const;

	bool ArePrerequisitesMet(FName NodeID) const;
	bool HasSufficientLevel(const struct FUWTechNodeData& Node, AActor* Player) const;
	bool HasSufficientResources(const struct FUWTechNodeData& Node, AActor* Player) const;

	/** Deducts costs (negative amounts via OnGivePlayerCurrency). */
	void ChargeResources(const struct FUWTechNodeData& Node, AActor* Player);

	/** Refunds RefundPct percent of costs (positive amounts). */
	void RefundResources(const struct FUWTechNodeData& Node, AActor* Player, int32 RefundPct);

	/** Completes the current research: marks researched, broadcasts events. */
	void CompleteCurrentResearch();

	/** Re-evaluates bUnlocked on every state from prerequisites. Fires OnNodeUnlocked for new ones. */
	void RecomputeUnlocks();

	/** Broadcasts OnResearchProgress at a throttled rate. */
	float TimeSinceLastProgressBroadcast = 0.0f;
	static constexpr float kProgressBroadcastInterval = 0.1f;
};
