// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "UWBTPPTypes.generated.h"

/**
 * BehaviorTree.CPP-style port for NALWorlds.
 *
 * Reactive behavior tree alternative to RPAI GOAP. Trees are described by either:
 *  - C++/Blueprint subclassing of UUWBTNode, or
 *  - XML / DataAsset configuration consumed by UUWBTNodeFactory.
 *
 * Tick model: every active node returns one of EUWBTNodeStatus per tick.
 * Composites aggregate child statuses according to their policy.
 * Decorators wrap a single child and gate / transform its execution.
 *
 * No external "BehaviorTree.CPP" library is linked; this is a native UE port
 * of the conceptual model (status enum, tick semantics, composites, decorators,
 * blackboard, XML-described trees).
 */

/** Tick status of a behavior tree node. */
UENUM(BlueprintType)
enum class EUWBTNodeStatus : uint8
{
	/** Not yet ticked this activation, or has been halted. */
	Idle		UMETA(DisplayName = "Idle"),

	/** Still working; should be ticked again next frame. */
	Running		UMETA(DisplayName = "Running"),

	/** Finished successfully this tick. */
	Success		UMETA(DisplayName = "Success"),

	/** Finished with failure this tick. */
	Failure		UMETA(DisplayName = "Failure")
};

/** Categorization used by the factory / editor tooling to surface UI affordances. */
UENUM(BlueprintType)
enum class EUWBTNodeType : uint8
{
	Action		UMETA(DisplayName = "Action"),
	Condition	UMETA(DisplayName = "Condition"),
	Sequence	UMETA(DisplayName = "Sequence"),
	Fallback	UMETA(DisplayName = "Fallback"),
	Parallel	UMETA(DisplayName = "Parallel"),
	Decorator	UMETA(DisplayName = "Decorator")
};

/** Aggregation policy for UUWBTParallel composites. */
UENUM(BlueprintType)
enum class EUWBTParallelPolicy : uint8
{
	/** All children must succeed; any failure fails the parallel. */
	RequireAllSuccess	UMETA(DisplayName = "Require All Success"),

	/** Any child success succeeds the parallel; all must finish for failure. */
	RequireOne			UMETA(DisplayName = "Require One"),

	/** All children must finish (Success or Failure) before completing; reports Success unless all failed. */
	RequireAll			UMETA(DisplayName = "Require All")
};

/**
 * Single key/value entry on the blackboard, also used to seed node configs
 * with named parameters via FUWBTNodeConfig::Params.
 *
 * Values are serialized as strings; convenience accessors on UWBTBlackboard
 * coerce them into float / FVector / AActor* etc.
 */
USTRUCT(BlueprintType)
struct UWAI_API FUWBTBlackboardEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP")
	FName Key;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP")
	FString Value;

	FUWBTBlackboardEntry() = default;
	FUWBTBlackboardEntry(FName InKey, const FString& InValue) : Key(InKey), Value(InValue) {}
};

/**
 * Static description of one node inside a tree definition.
 *
 * The factory consumes these recursively, instantiating UUWBTNode subclasses
 * looked up by NodeClass and forwarding Params via UUWBTNode::SetConfig.
 */
USTRUCT(BlueprintType)
struct UWAI_API FUWBTNodeConfig
{
	GENERATED_BODY()

	/** Stable id for debug / editor display; auto-generated if blank. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP")
	FName NodeID;

	/**
	 * Class key registered with UUWBTNodeFactory.
	 * Built-ins:  "Sequence", "Fallback", "Parallel", "ReactiveSequence",
	 *             "Inverter", "Repeater", "Timeout", "Cooldown", "BBCondition",
	 *             "MoveTo", "PlayAnim", "SetBB", "Wait", "Log".
	 * Custom classes can be registered by gameplay code at any time.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP")
	FName NodeClass;

	/**
	 * Child configurations (composites + decorators); leaves usually empty.
	 * Plain C++ (no UPROPERTY) because UHT forbids self-recursive USTRUCT via TArray.
	 * Built at XML parse time; not editable in details panel — author trees in XML.
	 */
	TArray<FUWBTNodeConfig> Children;

	/** Optional parameter list applied to the node after construction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP")
	TArray<FUWBTBlackboardEntry> Params;

	FUWBTNodeConfig() = default;
};
