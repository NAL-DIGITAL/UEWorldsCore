// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "MassEntityTypes.h"
#include "MassEntityHandle.h"
#include "AI/UWNPCTypes.h"
#include "UWMassNPCFragments.generated.h"

/**
 * Core NPC identity fragment — archetype index, role tag, unique ID.
 * Every Mass-layer NPC entity has this.
 */
USTRUCT()
struct UWAI_API FUWMassNPCFragment : public FMassFragment
{
	GENERATED_BODY()

	/** Index into NPC data registry (resolves to UUWAINPCData*) */
	uint16 NPCDataIndex = 0;

	/** NPC role tag (e.g., UW.AI.NPC.Guard) */
	FGameplayTag NPCRole;

	/** Cross-layer unique ID (matches FUWNPCHandle::UniqueID) */
	uint32 UniqueID = 0;

	/** Home position for wander/return behaviors */
	FVector HomeLocation = FVector::ZeroVector;
};

/**
 * Steering fragment — locomotion parameters for Mass-layer movement.
 * Ground NPCs use simplified NavMesh projection; flyers use full steering.
 */
USTRUCT()
struct UWAI_API FUWMassSteeringFragment : public FMassFragment
{
	GENERATED_BODY()

	float MaxSpeed = 600.0f;
	float MaxForce = 300.0f;
	FVector CurrentForce = FVector::ZeroVector;
	int8 AvoidanceRays = 5;
};

/**
 * Boids flocking fragment — entities with this form flocks via spatial hash.
 */
USTRUCT()
struct UWAI_API FUWMassFlockFragment : public FMassFragment
{
	GENERATED_BODY()

	uint16 FlockID = 0;
	float SeparationWeight = 1.0f;
	float AlignmentWeight = 1.0f;
	float CohesionWeight = 1.0f;
};

/**
 * Group membership fragment — links entity to UWNPCGroupSubsystem group.
 */
USTRUCT()
struct UWAI_API FUWMassGroupFragment : public FMassFragment
{
	GENERATED_BODY()

	FUWGroupHandle GroupHandle;
	uint8 GroupRole = 0;  // 0=member, 1=leader
	int8 FormationSlot = -1;
};

/**
 * Simplified combat state for Mass-layer NPCs.
 * Full RPAI GOAP runs only at Actor layer.
 */
USTRUCT()
struct UWAI_API FUWMassCombatFragment : public FMassFragment
{
	GENERATED_BODY()

	EUWMassCombatState State = EUWMassCombatState::Idle;
	FMassEntityHandle TargetEntity;
	uint8 HealthNormalized = 255;  // 0-255 maps to 0.0-1.0
	FVector ThreatDirection = FVector::ZeroVector;
};

/**
 * LOD management fragment — tracks distance to player and layer transitions.
 */
USTRUCT()
struct UWAI_API FUWMassLODFragment : public FMassFragment
{
	GENERATED_BODY()

	float DistanceToNearestPlayer = MAX_FLT;
	float PromotionTimer = 0.0f;
	EUWNPCLayerState LayerState = EUWNPCLayerState::Mass;
};
