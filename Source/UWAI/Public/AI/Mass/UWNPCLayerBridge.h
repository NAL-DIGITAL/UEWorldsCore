// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MassEntityTypes.h"
#include "MassEntityHandle.h"
#include "AI/UWNPCTypes.h"
#include "UWNPCLayerBridge.generated.h"

class UUWAINPCData;
class AUWNPCCharacter;
struct FMassEntityManager;

/**
 * Ghost-layer NPC entry — minimal data for NPCs too far to simulate.
 * No MassEntity overhead. Just position + archetype index.
 */
USTRUCT()
struct UWAI_API FUWGhostNPC
{
	GENERATED_BODY()

	uint32 UniqueID = 0;
	uint16 NPCDataIndex = 0;
	FVector Location = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	float HealthPercent = 1.0f;
	FUWGroupHandle GroupHandle;
};

/**
 * UUWNPCLayerBridge — manages Ghost ↔ Mass ↔ Actor layer transitions.
 *
 * Three-layer LOD system:
 *   Ghost: Pure data, no simulation, no visual. For NPCs far from all players.
 *   Mass:  MassEntity ECS + Instanced Static Mesh. Simulated via processors.
 *   Actor: Full AUWNPCCharacter with RPAI GOAP, GAS, animations.
 *
 * The LOD processor marks entities for promotion/demotion. This subsystem
 * processes those transitions each frame via Tick.
 *
 * ISM management uses swap-with-last pattern for O(1) removal.
 */
UCLASS()
class UWAI_API UUWNPCLayerBridge : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// ─── NPC Data Registry ────────────────────────────────────────

	/** Register an NPC archetype, returns index for fragment lookup */
	uint16 RegisterNPCData(UUWAINPCData* NPCData);

	/** Resolve index back to data asset */
	const UUWAINPCData* GetNPCData(uint16 Index) const;

	// ─── Layer Transitions ────────────────────────────────────────

	/** Spawn a new NPC at Ghost layer */
	FUWNPCHandle SpawnGhost(UUWAINPCData* NPCData, const FVector& Location, const FRotator& Rotation);

	/** Promote Ghost → Mass (create MassEntity + ISM instance) */
	void PromoteToMass(uint32 UniqueID);

	/** Promote Mass → Actor (spawn AUWNPCCharacter, destroy entity) */
	void PromoteToActor(FMassEntityHandle EntityHandle);

	/** Demote Actor → Mass (extract state, destroy actor, create entity) */
	void DemoteToMass(AUWNPCCharacter* NPC);

	/** Demote Mass → Ghost (remove entity, keep data) */
	void DemoteToGhost(FMassEntityHandle EntityHandle);

	// ─── Queries ──────────────────────────────────────────────────

	/** Get the current layer state of an NPC by unique ID */
	EUWNPCLayerState GetLayerState(uint32 UniqueID) const;

	/** Get total NPC count across all layers */
	int32 GetTotalNPCCount() const;

	int32 GetGhostCount() const { return GhostNPCs.Num(); }
	int32 GetMassEntityCount() const { return MassEntityMap.Num(); }
	int32 GetActorCount() const { return ActorMap.Num(); }

	// ─── Serialization ───────────────────────────────────────────

	/** Serialize all NPC state across all layers to binary blob */
	void SerializeNPCWorldState(TArray<uint8>& OutBlob) const;

	/** Deserialize and restore NPC world state */
	void DeserializeNPCWorldState(const TArray<uint8>& InBlob);

private:
	/** Processes pending layer transitions flagged by LOD processor */
	void ProcessPendingTransitions();

	/** Generate unique NPC ID */
	uint32 GenerateUniqueID();

	// ─── Data ─────────────────────────────────────────────────────

	/** NPC archetype registry — index → data asset */
	UPROPERTY()
	TArray<TObjectPtr<UUWAINPCData>> NPCDataRegistry;

	/** Ghost layer NPCs (pure data, no simulation) */
	TMap<uint32, FUWGhostNPC> GhostNPCs;

	/** Mass layer NPCs — UniqueID → MassEntity handle */
	TMap<uint32, FMassEntityHandle> MassEntityMap;

	/** Actor layer NPCs — UniqueID → Actor */
	TMap<uint32, TWeakObjectPtr<AUWNPCCharacter>> ActorMap;

	/** Get the MassEntity manager from the world subsystem */
	FMassEntityManager* GetEntityManager() const;

	/** Next unique ID for NPC creation */
	uint32 NextUniqueID = 1;

	/** Max actors allowed simultaneously */
	int32 MaxActorPopulation = 25;
};
