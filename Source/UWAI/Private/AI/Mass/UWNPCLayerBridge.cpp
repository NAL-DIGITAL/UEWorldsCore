// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Mass/UWNPCLayerBridge.h"
#include "AI/Mass/UWMassNPCFragments.h"
#include "AI/UWNPCCharacter.h"
#include "AI/UWAIController.h"
#include "AI/UWAINPCData.h"
#include "AI/UWNPCGroupSubsystem.h"
#include "MassEntitySubsystem.h"
#include "MassCommonFragments.h"
#include "MassMovementFragments.h"
#include "MassExecutionContext.h"
#include "Engine/World.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"

void UUWNPCLayerBridge::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

FMassEntityManager* UUWNPCLayerBridge::GetEntityManager() const
{
	if (UMassEntitySubsystem* MassSubsystem = GetWorld()->GetSubsystem<UMassEntitySubsystem>())
	{
		return &MassSubsystem->GetMutableEntityManager();
	}
	return nullptr;
}

void UUWNPCLayerBridge::Deinitialize()
{
	GhostNPCs.Reset();
	MassEntityMap.Reset();
	ActorMap.Reset();
	Super::Deinitialize();
}

void UUWNPCLayerBridge::Tick(float DeltaTime)
{
	ProcessPendingTransitions();
}

TStatId UUWNPCLayerBridge::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWNPCLayerBridge, STATGROUP_Tickables);
}

// ─── NPC Data Registry ───────────────────────────────────────────

uint16 UUWNPCLayerBridge::RegisterNPCData(UUWAINPCData* NPCData)
{
	const int32 Index = NPCDataRegistry.AddUnique(NPCData);
	return static_cast<uint16>(Index);
}

const UUWAINPCData* UUWNPCLayerBridge::GetNPCData(uint16 Index) const
{
	if (NPCDataRegistry.IsValidIndex(Index))
	{
		return NPCDataRegistry[Index];
	}
	return nullptr;
}

// ─── Layer Transitions ───────────────────────────────────────────

FUWNPCHandle UUWNPCLayerBridge::SpawnGhost(UUWAINPCData* NPCData, const FVector& Location, const FRotator& Rotation)
{
	const uint32 ID = GenerateUniqueID();
	const uint16 DataIndex = RegisterNPCData(NPCData);

	FUWGhostNPC Ghost;
	Ghost.UniqueID = ID;
	Ghost.NPCDataIndex = DataIndex;
	Ghost.Location = Location;
	Ghost.Rotation = Rotation;
	Ghost.HealthPercent = 1.0f;

	GhostNPCs.Add(ID, Ghost);

	return FUWNPCHandle(ID);
}

void UUWNPCLayerBridge::PromoteToMass(uint32 UniqueID)
{
	FUWGhostNPC* Ghost = GhostNPCs.Find(UniqueID);
	if (!Ghost || !GetEntityManager())
	{
		return;
	}

	FMassEntityManager& Manager = *GetEntityManager();

	// Create archetype with our fragments + standard MassGameplay fragments
	const FMassArchetypeHandle Archetype = Manager.CreateArchetype(
		TConstArrayView<const UScriptStruct*>({
			FTransformFragment::StaticStruct(),
			FMassVelocityFragment::StaticStruct(),
			FUWMassNPCFragment::StaticStruct(),
			FUWMassSteeringFragment::StaticStruct(),
			FUWMassCombatFragment::StaticStruct(),
			FUWMassLODFragment::StaticStruct(),
			FUWMassGroupFragment::StaticStruct()
		}));

	const FMassEntityHandle Entity = Manager.CreateEntity(Archetype);

	// Initialize fragments from ghost data
	if (FTransformFragment* TransformFrag = Manager.GetFragmentDataPtr<FTransformFragment>(Entity))
	{
		FTransform Transform;
		Transform.SetLocation(Ghost->Location);
		Transform.SetRotation(Ghost->Rotation.Quaternion());
		TransformFrag->SetTransform(Transform);
	}

	if (FUWMassNPCFragment* NPCFrag = Manager.GetFragmentDataPtr<FUWMassNPCFragment>(Entity))
	{
		NPCFrag->NPCDataIndex = Ghost->NPCDataIndex;
		NPCFrag->UniqueID = Ghost->UniqueID;
		NPCFrag->HomeLocation = Ghost->Location;

		if (const UUWAINPCData* Data = GetNPCData(Ghost->NPCDataIndex))
		{
			NPCFrag->NPCRole = Data->NPCType;
		}
	}

	if (FUWMassCombatFragment* CombatFrag = Manager.GetFragmentDataPtr<FUWMassCombatFragment>(Entity))
	{
		CombatFrag->HealthNormalized = static_cast<uint8>(Ghost->HealthPercent * 255.0f);
	}

	if (FUWMassGroupFragment* GroupFrag = Manager.GetFragmentDataPtr<FUWMassGroupFragment>(Entity))
	{
		GroupFrag->GroupHandle = Ghost->GroupHandle;
	}

	if (FUWMassLODFragment* LODFrag = Manager.GetFragmentDataPtr<FUWMassLODFragment>(Entity))
	{
		LODFrag->LayerState = EUWNPCLayerState::Mass;
	}

	MassEntityMap.Add(UniqueID, Entity);
	GhostNPCs.Remove(UniqueID);
}

void UUWNPCLayerBridge::PromoteToActor(FMassEntityHandle EntityHandle)
{
	if (!GetEntityManager() || !EntityHandle.IsValid())
	{
		return;
	}

	FMassEntityManager& Manager = *GetEntityManager();

	// Read fragment data before destroying entity
	const FUWMassNPCFragment* NPCFrag = Manager.GetFragmentDataPtr<FUWMassNPCFragment>(EntityHandle);
	const FTransformFragment* TransformFrag = Manager.GetFragmentDataPtr<FTransformFragment>(EntityHandle);
	const FUWMassCombatFragment* CombatFrag = Manager.GetFragmentDataPtr<FUWMassCombatFragment>(EntityHandle);
	const FUWMassGroupFragment* GroupFrag = Manager.GetFragmentDataPtr<FUWMassGroupFragment>(EntityHandle);

	if (!NPCFrag || !TransformFrag)
	{
		return;
	}

	// Check actor population limit
	if (ActorMap.Num() >= MaxActorPopulation)
	{
		return;
	}

	const UUWAINPCData* NPCData = GetNPCData(NPCFrag->NPCDataIndex);
	if (!NPCData)
	{
		return;
	}

	const uint32 UniqueID = NPCFrag->UniqueID;
	const FTransform SpawnTransform = TransformFrag->GetTransform();
	const float HealthPercent = CombatFrag ? (CombatFrag->HealthNormalized / 255.0f) : 1.0f;
	const FUWGroupHandle GroupHandle = GroupFrag ? GroupFrag->GroupHandle : FUWGroupHandle();

	// Destroy the Mass entity
	Manager.DestroyEntity(EntityHandle);
	MassEntityMap.Remove(UniqueID);

	// Spawn full actor
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	SpawnParams.Owner = nullptr;
	AUWNPCCharacter* NPC = World->SpawnActor<AUWNPCCharacter>(
		SpawnTransform.GetLocation(), SpawnTransform.GetRotation().Rotator(), SpawnParams);

	if (!NPC)
	{
		return;
	}

	// Apply state from Mass layer
	// The AI controller's OnPossess will handle full initialization from NPCData.
	// We store the unique ID so the controller can find it.
	NPC->NPCHandle = FUWNPCHandle(UniqueID);

	// Register in actor map
	ActorMap.Add(UniqueID, NPC);

	// Register with group subsystem
	if (GroupHandle.IsValid())
	{
		if (UUWNPCGroupSubsystem* GroupSys = World->GetSubsystem<UUWNPCGroupSubsystem>())
		{
			GroupSys->RegisterNPCActor(FUWNPCHandle(UniqueID), NPC);
			GroupSys->JoinGroup(FUWNPCHandle(UniqueID), GroupHandle);
		}
	}
}

void UUWNPCLayerBridge::DemoteToMass(AUWNPCCharacter* NPC)
{
	if (!NPC || !GetEntityManager())
	{
		return;
	}

	const uint32 UniqueID = NPC->NPCHandle.UniqueID;
	const FTransform CurrentTransform = NPC->GetActorTransform();

	// Extract group handle before cleanup
	FUWGroupHandle GroupHandle;
	if (UUWNPCGroupSubsystem* GroupSys = GetWorld()->GetSubsystem<UUWNPCGroupSubsystem>())
	{
		GroupHandle = GroupSys->GetNPCGroup(NPC->NPCHandle);
		GroupSys->LeaveGroup(NPC->NPCHandle);
		GroupSys->UnregisterNPCActor(NPC->NPCHandle);
	}

	// Find NPCData index
	uint16 NPCDataIndex = 0;
	// Try to read from NPC's controller
	if (AUWAIController* AIController = Cast<AUWAIController>(NPC->GetController()))
	{
		if (UUWAINPCData* Data = AIController->GetNPCData())
		{
			NPCDataIndex = RegisterNPCData(Data);
		}
	}

	// Destroy the actor
	ActorMap.Remove(UniqueID);
	NPC->Destroy();

	// Create Mass entity
	FMassEntityManager& Manager = *GetEntityManager();

	const FMassArchetypeHandle Archetype = Manager.CreateArchetype(
		TConstArrayView<const UScriptStruct*>({
			FTransformFragment::StaticStruct(),
			FMassVelocityFragment::StaticStruct(),
			FUWMassNPCFragment::StaticStruct(),
			FUWMassSteeringFragment::StaticStruct(),
			FUWMassCombatFragment::StaticStruct(),
			FUWMassLODFragment::StaticStruct(),
			FUWMassGroupFragment::StaticStruct()
		}));

	const FMassEntityHandle Entity = Manager.CreateEntity(Archetype);

	if (FTransformFragment* TransformFrag = Manager.GetFragmentDataPtr<FTransformFragment>(Entity))
	{
		TransformFrag->SetTransform(CurrentTransform);
	}

	if (FUWMassNPCFragment* NPCFrag = Manager.GetFragmentDataPtr<FUWMassNPCFragment>(Entity))
	{
		NPCFrag->NPCDataIndex = NPCDataIndex;
		NPCFrag->UniqueID = UniqueID;
		NPCFrag->HomeLocation = CurrentTransform.GetLocation();
	}

	if (FUWMassLODFragment* LODFrag = Manager.GetFragmentDataPtr<FUWMassLODFragment>(Entity))
	{
		LODFrag->LayerState = EUWNPCLayerState::Mass;
	}

	if (FUWMassGroupFragment* GroupFrag = Manager.GetFragmentDataPtr<FUWMassGroupFragment>(Entity))
	{
		GroupFrag->GroupHandle = GroupHandle;
	}

	MassEntityMap.Add(UniqueID, Entity);
}

void UUWNPCLayerBridge::DemoteToGhost(FMassEntityHandle EntityHandle)
{
	if (!GetEntityManager() || !EntityHandle.IsValid())
	{
		return;
	}

	FMassEntityManager& Manager = *GetEntityManager();

	const FUWMassNPCFragment* NPCFrag = Manager.GetFragmentDataPtr<FUWMassNPCFragment>(EntityHandle);
	const FTransformFragment* TransformFrag = Manager.GetFragmentDataPtr<FTransformFragment>(EntityHandle);
	const FUWMassCombatFragment* CombatFrag = Manager.GetFragmentDataPtr<FUWMassCombatFragment>(EntityHandle);
	const FUWMassGroupFragment* GroupFrag = Manager.GetFragmentDataPtr<FUWMassGroupFragment>(EntityHandle);

	if (!NPCFrag)
	{
		return;
	}

	FUWGhostNPC Ghost;
	Ghost.UniqueID = NPCFrag->UniqueID;
	Ghost.NPCDataIndex = NPCFrag->NPCDataIndex;
	Ghost.Location = TransformFrag ? TransformFrag->GetTransform().GetLocation() : FVector::ZeroVector;
	Ghost.Rotation = TransformFrag ? TransformFrag->GetTransform().GetRotation().Rotator() : FRotator::ZeroRotator;
	Ghost.HealthPercent = CombatFrag ? (CombatFrag->HealthNormalized / 255.0f) : 1.0f;
	Ghost.GroupHandle = GroupFrag ? GroupFrag->GroupHandle : FUWGroupHandle();

	const uint32 UniqueID = NPCFrag->UniqueID;
	Manager.DestroyEntity(EntityHandle);
	MassEntityMap.Remove(UniqueID);
	GhostNPCs.Add(UniqueID, Ghost);
}

// ─── Queries ─────────────────────────────────────────────────────

EUWNPCLayerState UUWNPCLayerBridge::GetLayerState(uint32 UniqueID) const
{
	if (ActorMap.Contains(UniqueID))
	{
		return EUWNPCLayerState::Actor;
	}
	if (MassEntityMap.Contains(UniqueID))
	{
		return EUWNPCLayerState::Mass;
	}
	if (GhostNPCs.Contains(UniqueID))
	{
		return EUWNPCLayerState::Ghost;
	}
	return EUWNPCLayerState::Ghost;
}

int32 UUWNPCLayerBridge::GetTotalNPCCount() const
{
	return GhostNPCs.Num() + MassEntityMap.Num() + ActorMap.Num();
}

// ─── Pending Transitions ─────────────────────────────────────────

void UUWNPCLayerBridge::ProcessPendingTransitions()
{
	FMassEntityManager* Manager = GetEntityManager();
	if (!Manager)
	{
		return;
	}

	// Collect entities pending promotion/demotion
	TArray<FMassEntityHandle> ToPromote;
	TArray<FMassEntityHandle> ToDemoteGhost;

	for (const auto& Pair : MassEntityMap)
	{
		if (!Pair.Value.IsValid())
		{
			continue;
		}

		const FUWMassLODFragment* LODFrag = Manager->GetFragmentDataPtr<FUWMassLODFragment>(Pair.Value);
		if (!LODFrag)
		{
			continue;
		}

		if (LODFrag->LayerState == EUWNPCLayerState::PendingPromotion)
		{
			ToPromote.Add(Pair.Value);
		}
		else if (LODFrag->LayerState == EUWNPCLayerState::Ghost)
		{
			ToDemoteGhost.Add(Pair.Value);
		}
	}

	// Process promotions (Mass → Actor)
	for (const FMassEntityHandle& Entity : ToPromote)
	{
		if (ActorMap.Num() < MaxActorPopulation)
		{
			PromoteToActor(Entity);
		}
	}

	// Process demotions (Mass → Ghost)
	for (const FMassEntityHandle& Entity : ToDemoteGhost)
	{
		DemoteToGhost(Entity);
	}

	// Check Ghosts that should become Mass (proximity check)
	TArray<uint32> GhostsToPromote;
	if (const UWorld* World = GetWorld())
	{
		TArray<FVector> PlayerLocations;
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (const APlayerController* PC = It->Get())
			{
				if (const APawn* Pawn = PC->GetPawn())
				{
					PlayerLocations.Add(Pawn->GetActorLocation());
				}
			}
		}

		for (const auto& Pair : GhostNPCs)
		{
			for (const FVector& PlayerLoc : PlayerLocations)
			{
				if (FVector::Dist(Pair.Value.Location, PlayerLoc) < 5000.0f)
				{
					GhostsToPromote.Add(Pair.Key);
					break;
				}
			}
		}
	}

	for (uint32 ID : GhostsToPromote)
	{
		PromoteToMass(ID);
	}
}

uint32 UUWNPCLayerBridge::GenerateUniqueID()
{
	return NextUniqueID++;
}

// ─── Serialization ───────────────────────────────────────────────

void UUWNPCLayerBridge::SerializeNPCWorldState(TArray<uint8>& OutBlob) const
{
	FMemoryWriter Writer(OutBlob);

	// Version tag
	int32 Version = 1;
	Writer << Version;

	// Ghost NPCs
	int32 GhostCount = GhostNPCs.Num();
	Writer << GhostCount;
	for (const auto& Pair : GhostNPCs)
	{
		FUWGhostNPC Ghost = Pair.Value;
		Writer << Ghost.UniqueID;
		Writer << Ghost.NPCDataIndex;
		Writer << Ghost.Location;
		Writer << Ghost.Rotation;
		Writer << Ghost.HealthPercent;
		Writer << Ghost.GroupHandle.GroupID;
	}

	// Mass NPCs — read fragment data and serialize
	int32 MassCount = MassEntityMap.Num();
	Writer << MassCount;
	FMassEntityManager* ManagerForSave = GetEntityManager();
	if (ManagerForSave)
	{
		for (const auto& Pair : MassEntityMap)
		{
			uint32 UniqueID = Pair.Key;
			Writer << UniqueID;

			if (Pair.Value.IsValid())
			{
				const FUWMassNPCFragment* NPCFrag = ManagerForSave->GetFragmentDataPtr<FUWMassNPCFragment>(Pair.Value);
				const FTransformFragment* TransformFrag = ManagerForSave->GetFragmentDataPtr<FTransformFragment>(Pair.Value);
				const FUWMassCombatFragment* CombatFrag = ManagerForSave->GetFragmentDataPtr<FUWMassCombatFragment>(Pair.Value);

				uint16 DataIndex = NPCFrag ? NPCFrag->NPCDataIndex : static_cast<uint16>(0);
				FVector Location = TransformFrag ? TransformFrag->GetTransform().GetLocation() : FVector::ZeroVector;
				FRotator Rotation = TransformFrag ? TransformFrag->GetTransform().GetRotation().Rotator() : FRotator::ZeroRotator;
				float Health = CombatFrag ? (CombatFrag->HealthNormalized / 255.0f) : 1.0f;

				Writer << DataIndex;
				Writer << Location;
				Writer << Rotation;
				Writer << Health;
			}
		}
	}

	// Next unique ID for continuity
	uint32 NextID = NextUniqueID;
	Writer << NextID;
}

void UUWNPCLayerBridge::DeserializeNPCWorldState(const TArray<uint8>& InBlob)
{
	if (InBlob.IsEmpty())
	{
		return;
	}

	FMemoryReader Reader(InBlob);

	int32 Version = 0;
	Reader << Version;

	if (Version != 1)
	{
		return;
	}

	// Clear existing state
	GhostNPCs.Reset();
	// Note: Mass entities and actors should be cleaned up before calling this

	// Ghost NPCs
	int32 GhostCount = 0;
	Reader << GhostCount;
	for (int32 i = 0; i < GhostCount; ++i)
	{
		FUWGhostNPC Ghost;
		Reader << Ghost.UniqueID;
		Reader << Ghost.NPCDataIndex;
		Reader << Ghost.Location;
		Reader << Ghost.Rotation;
		Reader << Ghost.HealthPercent;
		Reader << Ghost.GroupHandle.GroupID;

		GhostNPCs.Add(Ghost.UniqueID, Ghost);
	}

	// Mass NPCs — deserialize as ghosts, ProcessPendingTransitions will promote them
	int32 MassCount = 0;
	Reader << MassCount;
	for (int32 i = 0; i < MassCount; ++i)
	{
		FUWGhostNPC Ghost;
		Reader << Ghost.UniqueID;
		Reader << Ghost.NPCDataIndex;
		Reader << Ghost.Location;
		Reader << Ghost.Rotation;
		Reader << Ghost.HealthPercent;

		GhostNPCs.Add(Ghost.UniqueID, Ghost);
	}

	// Restore next unique ID
	Reader << NextUniqueID;
}
