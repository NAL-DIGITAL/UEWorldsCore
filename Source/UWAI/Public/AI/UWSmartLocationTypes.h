// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWSmartLocationTypes.generated.h"

// =============================================================================
// FUWTuple — A fact in the tuple space.
// e.g., seat(chair1), reserved(chair1, npc3), sitting(npc3, chair1)
// =============================================================================
USTRUCT(BlueprintType)
struct UWAI_API FUWTuple
{
	GENERATED_BODY()

	/** Predicate name, e.g., "seat", "reserved", "sitting", "timer" */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	FName Predicate;

	/** Arguments, e.g., ["chair1"], ["chair1", "npc3"] */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	TArray<FName> Args;

	/** When this tuple was added (game time) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI|SmartLocation")
	double Timestamp = 0.0;

	/** Equality: same Predicate and same Args (ignore Timestamp) */
	bool operator==(const FUWTuple& Other) const;

	/** Helper to create tuples quickly */
	static FUWTuple Make(FName InPredicate, TArray<FName> InArgs);
};

// =============================================================================
// FUWTuplePredicate — A pattern to match against the tuple space.
// NAME_None in ArgPattern = wildcard (matches any value at that position).
// =============================================================================
USTRUCT(BlueprintType)
struct UWAI_API FUWTuplePredicate
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	FName Predicate;

	/** Pattern args. NAME_None = match any value at this position. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	TArray<FName> ArgPattern;

	/** If true, this predicate must NOT match (negation) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	bool bNegated = false;
};

// =============================================================================
// FUWTupleSpace — Local blackboard for a Smart Location.
// NOT a UObject — plain struct, stored directly on the location actor.
// =============================================================================
USTRUCT(BlueprintType)
struct UWAI_API FUWTupleSpace
{
	GENERATED_BODY()

	/** Add a tuple to the space */
	void Add(const FUWTuple& Tuple);

	/** Remove a specific tuple (exact match on Predicate + Args). Returns true if found. */
	bool Remove(const FUWTuple& Tuple);

	/** Remove all tuples matching a predicate pattern. Returns count removed. */
	int32 RemoveMatching(FName Predicate, const TArray<FName>& ArgPattern);

	/** Query: find all tuples matching predicate and arg pattern (NAME_None = wildcard) */
	TArray<FUWTuple> Query(FName Predicate, const TArray<FName>& ArgPattern) const;

	/** Check if any tuple matches */
	bool Contains(FName Predicate, const TArray<FName>& ArgPattern) const;

	/** Evaluate a predicate (handles negation) */
	bool EvaluatePredicate(const FUWTuplePredicate& Pred) const;

	/** Evaluate ALL predicates (conjunction — all must pass) */
	bool EvaluateAll(const TArray<FUWTuplePredicate>& Predicates) const;

	/** Clear all tuples */
	void Clear();

	/** Number of tuples */
	int32 Num() const;

private:
	/** Stored by predicate name for fast lookup.
	 *  Not UPROPERTY — TMultiMap is not supported by UHT. FUWTuple has no UObject refs. */
	TMultiMap<FName, FUWTuple> Store;
};

// =============================================================================
// EUWEmitterType — How a Smart Location recruits/manages NPCs
// =============================================================================
UENUM(BlueprintType)
enum class EUWEmitterType : uint8
{
	/** Allocates roles, runs rule script (most common) */
	Script,
	/** Spawns specific NPCs for the scene */
	Spawn,
	/** Player can interact to join */
	Player,
	/** Just informs NPCs of location existence */
	Notification
};

// =============================================================================
// FUWAmbientRole — A role in a Smart Location scene
// e.g., "sitter", "talker", "vendor", "guard"
// =============================================================================
USTRUCT(BlueprintType)
struct UWAI_API FUWAmbientRole
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	FGameplayTag RoleTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation",
		meta = (ClampMin = 0))
	int32 MinCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation",
		meta = (ClampMin = 1))
	int32 MaxCount = 2;

	/** NPC must have ALL these tags to fill this role */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	FGameplayTagContainer RequiredNPCTags;
};

// =============================================================================
// FUWAmbientRule — A STRIPS-like rule for Smart Location scripts.
// Preconditions check the tuple space; effects modify it.
// =============================================================================
USTRUCT(BlueprintType)
struct UWAI_API FUWAmbientRule
{
	GENERATED_BODY()

	/** Which role can execute this rule */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	FGameplayTag RoleTag;

	/** FSM state filter (NAME_None = any state) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	FName StateName;

	/** All must match the tuple space for this rule to fire */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	TArray<FUWTuplePredicate> Preconditions;

	/** Action to perform (maps to montage/behavior via tag) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	FGameplayTag ActionTag;

	/** Additional params for the action (animation name, speed, target, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	TMap<FName, FString> ActionParams;

	/** Immediate effects: tuples added when rule fires */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	TArray<FUWTuple> AddTuples;

	/** Immediate effects: tuples removed when rule fires */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	TArray<FUWTuple> RemoveTuples;

	/** Deferred effects: tuples added after action completes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	TArray<FUWTuple> DeferredAddTuples;

	/** Deferred effects: tuples removed after action completes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	TArray<FUWTuple> DeferredRemoveTuples;

	/** FSM state transition after action completes (NAME_None = no change) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	FName NextState;

	/** If true, NPC leaves the Smart Location after this action */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	bool bTerminatesActor = false;

	/** Higher priority rules evaluated first */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation",
		meta = (ClampMin = 0))
	int32 Priority = 0;
};

// =============================================================================
// FUWParticipantState — Runtime per-NPC state in a Smart Location
// =============================================================================
USTRUCT()
struct FUWParticipantState
{
	GENERATED_BODY()

	FGameplayTag RoleTag;
	FName CurrentState; // FSM state, NAME_None = initial
	bool bActionInProgress = false;
	FGameplayTag CurrentActionTag;
	int32 ActiveRuleIndex = -1; // Index into RuleSet for deferred effects
};
