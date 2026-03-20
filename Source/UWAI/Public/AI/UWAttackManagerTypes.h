// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWAttackManagerTypes.generated.h"

/**
 * Result of requesting an attack slot from the Attack Manager.
 */
UENUM(BlueprintType)
enum class EUWSlotResult : uint8
{
	/** Slot assigned successfully */
	Granted,
	/** No grid capacity remaining for the requested weight */
	Denied_Full,
	/** All slots are locked (mid-attack animations) */
	Denied_Locked,
	/** NPC is too far from the outer circle to be assigned */
	Denied_Distance
};

/**
 * FUWAttackSlot — A single position around a target where an NPC can stand and attack.
 * 8 slots are arranged evenly around the target at OuterRadius distance.
 */
USTRUCT(BlueprintType)
struct UWAI_API FUWAttackSlot
{
	GENERATED_BODY()

	/** Calculated world-space position from owner location + angle */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI|Combat")
	FVector WorldPosition = FVector::ZeroVector;

	/** The NPC currently assigned to this slot (nullptr = empty) */
	TWeakObjectPtr<AActor> AssignedNPC;

	/** True while the assigned NPC is executing an attack animation */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI|Combat")
	bool bLocked = false;

	/** Angle in radians relative to the owner, used for position calculation */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI|Combat")
	float Angle = 0.f;
};

/**
 * FUWAttackGrid — The "Kung-Fu Circle" surrounding a single target actor.
 *
 * Based on Game AI Pro's "Belgian AI" pattern from Kingdoms of Amalur:
 * NPCs request slots (grid capacity) and then request permission to attack
 * (attack capacity). This creates readable, cinematic melee combat where
 * enemies don't all pile on simultaneously.
 *
 * Grid capacity limits how many NPCs can surround the target.
 * Attack capacity limits how many can actively swing at once.
 */
USTRUCT(BlueprintType)
struct UWAI_API FUWAttackGrid
{
	GENERATED_BODY()

	/** The target actor being attacked */
	TWeakObjectPtr<AActor> OwnerActor;

	/** Maximum total grid weight (limits how many NPCs can surround) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Combat")
	int32 GridCapacity = 12;

	/** Current remaining grid weight */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI|Combat")
	int32 AvailableGridCapacity = 12;

	/** Maximum total attack weight (limits concurrent attackers) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Combat")
	int32 AttackCapacity = 10;

	/** Current remaining attack weight */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI|Combat")
	int32 AvailableAttackCapacity = 10;

	/** Inner radius: melee attack distance from target */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Combat", meta = (ClampMin = "50.0"))
	float InnerRadius = 200.f;

	/** Outer radius: staging/approach distance where slot positions are placed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Combat", meta = (ClampMin = "100.0"))
	float OuterRadius = 500.f;

	/** The 8 evenly-spaced slots around the target */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI|Combat")
	TArray<FUWAttackSlot> Slots;

	/** NPC → slot index for quick lookup */
	TMap<TWeakObjectPtr<AActor>, int32> NPCSlotMap;

	/** NPC → currently reserved attack weight */
	TMap<TWeakObjectPtr<AActor>, int32> NPCAttackWeightMap;

	/** NPC → grid weight consumed when the slot was granted */
	TMap<TWeakObjectPtr<AActor>, int32> NPCGridWeightMap;

	/** Last known owner location for movement detection */
	FVector LastOwnerLocation = FVector::ZeroVector;

	/** Create 8 evenly-spaced slots (call once on grid creation) */
	void InitializeSlots();

	/** Recalculate slot world positions from current owner location */
	void RecalculateSlotPositions();

	/** Find the closest unoccupied slot to the given NPC position. Returns INDEX_NONE if all full. */
	int32 FindClosestAvailableSlot(const FVector& NPCPosition) const;

	/** Remove entries for destroyed actors */
	void CleanupDeadNPCs();
};
