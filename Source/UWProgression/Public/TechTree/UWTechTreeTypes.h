// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Engine/Texture2D.h"
#include "UObject/SoftObjectPtr.h"
#include "UWTechTreeTypes.generated.h"

/**
 * Status of a node within the tech tree, derived from FUWTechNodeState and the
 * subsystem's CurrentResearchID. Pure presentation enum — never serialized.
 */
UENUM(BlueprintType)
enum class EUWTechNodeStatus : uint8
{
	/** Prerequisites not satisfied — node is hidden or grayed-out */
	Locked       UMETA(DisplayName = "Locked"),

	/** Prerequisites met but research has not started */
	Available    UMETA(DisplayName = "Available"),

	/** Currently being researched (CurrentResearchID == NodeID) */
	InProgress   UMETA(DisplayName = "InProgress"),

	/** Already researched — its unlocks are active */
	Researched   UMETA(DisplayName = "Researched"),
};

/**
 * Static data describing a single tech tree node. Authored inside a
 * UUWTechTreeAsset (UPrimaryDataAsset). All identifiers are FName so the
 * structure is stable across renames and easy to save.
 *
 * Prerequisites = AND-logic by default. Empty Prerequisites means a root node.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWTechNodeData
{
	GENERATED_BODY()

	/** Unique stable identifier within the owning tree */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|Node")
	FName NodeID;

	/** Localized display name shown in UI */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|Node")
	FText DisplayName;

	/** Localized longer description / tooltip */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|Node", meta = (MultiLine = "true"))
	FText Description;

	/** Optional icon (soft ref so editor can show without forcing load) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|Node")
	TSoftObjectPtr<UTexture2D> Icon;

	/**
	 * IDs of nodes that must be in EUWTechNodeStatus::Researched before this
	 * node becomes Available. AND-logic. Cycles are detected by
	 * UUWTechTreeAsset::ValidateGraph().
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|Node")
	TArray<FName> Prerequisites;

	/**
	 * Map of currency-tag → amount that must be deducted when research starts.
	 * Keys are FNames of currencies registered in the economy module (e.g.
	 * "ResearchPoints", "Gold"). Empty map means the node is free.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|Cost")
	TMap<FName, int32> ResourceCosts;

	/** Time in seconds to complete research after it starts. Must be > 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|Cost", meta = (ClampMin = "0.01"))
	float ResearchTime = 60.0f;

	/** Player level required to research this node */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|Cost", meta = (ClampMin = "1"))
	int32 ResearchLevelRequired = 1;

	/**
	 * Tags that get conceptually unlocked when research completes. These are
	 * FNames (e.g. "Recipe.IronSword", "Building.Lab") that gameplay systems
	 * can query via UUWTechTreeSubsystem::IsTagUnlocked().
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|Unlocks")
	TArray<FName> UnlocksTags;

	/** Free-form gameplay tags for categorisation / filtering in UI */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|Node")
	FGameplayTagContainer NodeTags;

	FUWTechNodeData() = default;
};

/**
 * Runtime state for a single tech node. Persistable, replicable.
 *
 * `bUnlocked` means "prerequisites have been satisfied at some point";
 * the subsystem uses ArePrerequisitesMet() each tick rather than relying on
 * this flag, but the flag is kept for save/load and UI consumers that don't
 * want to re-evaluate the graph.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWTechNodeState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|State")
	FName NodeID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|State")
	bool bUnlocked = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|State")
	bool bResearched = false;

	/** Seconds accumulated against the node's ResearchTime. Only valid when this node is the active research. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|State", meta = (ClampMin = "0.0"))
	float ResearchProgress = 0.0f;

	FUWTechNodeState() = default;
	explicit FUWTechNodeState(FName InNodeID) : NodeID(InNodeID) {}
};

/**
 * Top-level save blob for the tech tree subsystem. One entry per node plus
 * the active research slot. Resource refunds are NOT serialized — they live
 * in the economy subsystem.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWTechTreeSaveState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|Save")
	TArray<FUWTechNodeState> NodeStates;

	/** Empty/None if nothing is being researched */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TechTree|Save")
	FName ActiveResearchID;

	FUWTechTreeSaveState() = default;
};
