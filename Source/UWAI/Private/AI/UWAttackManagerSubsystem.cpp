// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWAttackManagerSubsystem.h"
#include "UWAI.h"

// =============================================================================
// FUWAttackGrid
// =============================================================================

void FUWAttackGrid::InitializeSlots()
{
	constexpr int32 NumSlots = 8;
	Slots.SetNum(NumSlots);

	for (int32 i = 0; i < NumSlots; ++i)
	{
		Slots[i].Angle = static_cast<float>(i) * UE_PI / 4.0f;
		Slots[i].AssignedNPC = nullptr;
		Slots[i].bLocked = false;
		Slots[i].WorldPosition = FVector::ZeroVector;
	}

	RecalculateSlotPositions();
}

void FUWAttackGrid::RecalculateSlotPositions()
{
	const FVector OwnerLocation = OwnerActor.IsValid() ? OwnerActor->GetActorLocation() : LastOwnerLocation;
	LastOwnerLocation = OwnerLocation;

	for (FUWAttackSlot& Slot : Slots)
	{
		Slot.WorldPosition = OwnerLocation + FVector(
			FMath::Cos(Slot.Angle) * OuterRadius,
			FMath::Sin(Slot.Angle) * OuterRadius,
			0.0f);
	}
}

int32 FUWAttackGrid::FindClosestAvailableSlot(const FVector& NPCPosition) const
{
	int32 BestIndex = INDEX_NONE;
	float BestDistSq = TNumericLimits<float>::Max();

	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		if (Slots[i].AssignedNPC.IsValid())
		{
			continue; // Slot occupied
		}

		const float DistSq = FVector::DistSquared(NPCPosition, Slots[i].WorldPosition);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestIndex = i;
		}
	}

	return BestIndex;
}

void FUWAttackGrid::CleanupDeadNPCs()
{
	TArray<TWeakObjectPtr<AActor>> DeadNPCs;

	for (const auto& Pair : NPCSlotMap)
	{
		if (!Pair.Key.IsValid())
		{
			DeadNPCs.Add(Pair.Key);
		}
	}

	for (const TWeakObjectPtr<AActor>& DeadNPC : DeadNPCs)
	{
		// Find and clear the slot
		const int32* SlotIndexPtr = NPCSlotMap.Find(DeadNPC);
		if (SlotIndexPtr && *SlotIndexPtr >= 0 && *SlotIndexPtr < Slots.Num())
		{
			Slots[*SlotIndexPtr].AssignedNPC = nullptr;
			Slots[*SlotIndexPtr].bLocked = false;
		}

		// Restore grid capacity (clamped to total in case of accounting edge cases)
		const int32* GridWeightPtr = NPCGridWeightMap.Find(DeadNPC);
		if (GridWeightPtr)
		{
			AvailableGridCapacity = FMath::Min(AvailableGridCapacity + *GridWeightPtr, GridCapacity);
		}

		// Restore attack capacity if the NPC had an active attack
		const int32* AttackWeightPtr = NPCAttackWeightMap.Find(DeadNPC);
		if (AttackWeightPtr)
		{
			AvailableAttackCapacity = FMath::Min(AvailableAttackCapacity + *AttackWeightPtr, AttackCapacity);
		}

		NPCSlotMap.Remove(DeadNPC);
		NPCGridWeightMap.Remove(DeadNPC);
		NPCAttackWeightMap.Remove(DeadNPC);
	}
}

// =============================================================================
// UUWAttackManagerSubsystem
// =============================================================================

void UUWAttackManagerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	TickHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &UUWAttackManagerSubsystem::TickManager),
		0.0f); // Tick every frame

	UE_LOG(LogUWAI, Log, TEXT("UWAttackManagerSubsystem: Initialized"));
}

void UUWAttackManagerSubsystem::Deinitialize()
{
	if (TickHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
		TickHandle.Reset();
	}

	Grids.Empty();

	UE_LOG(LogUWAI, Log, TEXT("UWAttackManagerSubsystem: Deinitialized"));

	Super::Deinitialize();
}

bool UUWAttackManagerSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UUWAttackManagerSubsystem::TickManager(float DeltaTime)
{
	constexpr float MovementThreshold = 50.0f * 50.0f; // 50 cm squared

	TArray<TWeakObjectPtr<AActor>> DeadGrids;

	for (auto& Pair : Grids)
	{
		FUWAttackGrid& Grid = Pair.Value;

		// Remove grids whose owner is destroyed
		if (!Grid.OwnerActor.IsValid())
		{
			DeadGrids.Add(Pair.Key);
			continue;
		}

		// Recalculate slot positions if owner moved significantly
		const FVector CurrentLocation = Grid.OwnerActor->GetActorLocation();
		if (FVector::DistSquared(CurrentLocation, Grid.LastOwnerLocation) > MovementThreshold)
		{
			Grid.RecalculateSlotPositions();
		}

		// Cleanup destroyed NPCs
		Grid.CleanupDeadNPCs();
	}

	// Remove dead grids
	for (const TWeakObjectPtr<AActor>& DeadKey : DeadGrids)
	{
		Grids.Remove(DeadKey);
	}

	return true; // Continue ticking
}

FUWAttackGrid& UUWAttackManagerSubsystem::GetOrCreateGrid(AActor* TargetActor)
{
	TWeakObjectPtr<AActor> Key(TargetActor);
	FUWAttackGrid* Existing = Grids.Find(Key);
	if (Existing)
	{
		return *Existing;
	}

	FUWAttackGrid& NewGrid = Grids.Add(Key);
	NewGrid.OwnerActor = TargetActor;
	if (TargetActor)
	{
		NewGrid.LastOwnerLocation = TargetActor->GetActorLocation();
	}
	NewGrid.InitializeSlots();

	UE_LOG(LogUWAI, Verbose, TEXT("UWAttackManager: Created grid for %s"),
		TargetActor ? *TargetActor->GetName() : TEXT("null"));

	return NewGrid;
}

EUWSlotResult UUWAttackManagerSubsystem::RequestSlot(AActor* NPC, AActor* Target, int32 GridWeight)
{
	if (!NPC || !Target)
	{
		return EUWSlotResult::Denied_Full;
	}

	FUWAttackGrid& Grid = GetOrCreateGrid(Target);

	// Already has a slot
	if (Grid.NPCSlotMap.Contains(NPC))
	{
		return EUWSlotResult::Granted;
	}

	// Check grid capacity
	if (GridWeight > Grid.AvailableGridCapacity)
	{
		return EUWSlotResult::Denied_Full;
	}

	// Check if all slots are locked
	bool bAllLocked = true;
	for (const FUWAttackSlot& Slot : Grid.Slots)
	{
		if (!Slot.AssignedNPC.IsValid() || !Slot.bLocked)
		{
			bAllLocked = false;
			break;
		}
	}
	// Only report Denied_Locked if every single slot is occupied AND locked
	if (bAllLocked && Grid.Slots.Num() > 0)
	{
		// Double check: all slots are actually occupied
		bool bAllOccupied = true;
		for (const FUWAttackSlot& Slot : Grid.Slots)
		{
			if (!Slot.AssignedNPC.IsValid())
			{
				bAllOccupied = false;
				break;
			}
		}
		if (bAllOccupied)
		{
			return EUWSlotResult::Denied_Locked;
		}
	}

	// Find closest available slot
	const FVector NPCLocation = NPC->GetActorLocation();
	const int32 SlotIndex = Grid.FindClosestAvailableSlot(NPCLocation);

	if (SlotIndex == INDEX_NONE)
	{
		return EUWSlotResult::Denied_Full;
	}

	// Check distance: NPC must be within 2x outer radius to get a slot
	const float MaxApproachDist = Grid.OuterRadius * 2.0f;
	const FVector OwnerLocation = Grid.OwnerActor.IsValid()
		? Grid.OwnerActor->GetActorLocation()
		: Grid.LastOwnerLocation;
	const float DistToTarget = FVector::Dist(NPCLocation, OwnerLocation);
	if (DistToTarget > MaxApproachDist)
	{
		return EUWSlotResult::Denied_Distance;
	}

	// Assign the slot
	Grid.Slots[SlotIndex].AssignedNPC = NPC;
	Grid.NPCSlotMap.Add(NPC, SlotIndex);
	Grid.NPCGridWeightMap.Add(NPC, GridWeight);
	Grid.AvailableGridCapacity -= GridWeight;

	UE_LOG(LogUWAI, Verbose, TEXT("UWAttackManager: %s granted slot %d against %s (grid weight %d, remaining %d)"),
		*NPC->GetName(), SlotIndex, *Target->GetName(), GridWeight, Grid.AvailableGridCapacity);

	return EUWSlotResult::Granted;
}

bool UUWAttackManagerSubsystem::RequestAttack(AActor* NPC, AActor* Target, int32 AttackWeight)
{
	if (!NPC || !Target)
	{
		return false;
	}

	TWeakObjectPtr<AActor> Key(Target);
	FUWAttackGrid* Grid = Grids.Find(Key);
	if (!Grid)
	{
		return false;
	}

	// NPC must have a slot first
	const int32* SlotIndexPtr = Grid->NPCSlotMap.Find(NPC);
	if (!SlotIndexPtr)
	{
		UE_LOG(LogUWAI, Warning, TEXT("UWAttackManager: %s requested attack against %s but has no slot"),
			*NPC->GetName(), *Target->GetName());
		return false;
	}

	// Already attacking
	if (Grid->NPCAttackWeightMap.Contains(NPC))
	{
		return true;
	}

	// Check attack capacity
	if (AttackWeight > Grid->AvailableAttackCapacity)
	{
		return false;
	}

	// Grant attack: lock the slot and reserve attack capacity
	const int32 SlotIndex = *SlotIndexPtr;
	Grid->Slots[SlotIndex].bLocked = true;
	Grid->AvailableAttackCapacity -= AttackWeight;
	Grid->NPCAttackWeightMap.Add(NPC, AttackWeight);

	UE_LOG(LogUWAI, Verbose, TEXT("UWAttackManager: %s granted attack against %s (attack weight %d, remaining %d)"),
		*NPC->GetName(), *Target->GetName(), AttackWeight, Grid->AvailableAttackCapacity);

	return true;
}

void UUWAttackManagerSubsystem::ReleaseSlot(AActor* NPC, AActor* Target)
{
	if (!NPC || !Target)
	{
		return;
	}

	TWeakObjectPtr<AActor> Key(Target);
	FUWAttackGrid* Grid = Grids.Find(Key);
	if (!Grid)
	{
		return;
	}

	// Also release any active attack first
	ReleaseAttack(NPC, Target);

	// Find and clear the slot
	const int32* SlotIndexPtr = Grid->NPCSlotMap.Find(NPC);
	if (!SlotIndexPtr)
	{
		return;
	}

	const int32 SlotIndex = *SlotIndexPtr;
	if (SlotIndex >= 0 && SlotIndex < Grid->Slots.Num())
	{
		Grid->Slots[SlotIndex].AssignedNPC = nullptr;
		Grid->Slots[SlotIndex].bLocked = false;
	}

	// Restore grid capacity (clamped to total)
	const int32* GridWeightPtr = Grid->NPCGridWeightMap.Find(NPC);
	if (GridWeightPtr)
	{
		Grid->AvailableGridCapacity = FMath::Min(Grid->AvailableGridCapacity + *GridWeightPtr, Grid->GridCapacity);
	}

	Grid->NPCSlotMap.Remove(NPC);
	Grid->NPCGridWeightMap.Remove(NPC);

	UE_LOG(LogUWAI, Verbose, TEXT("UWAttackManager: %s released slot %d against %s"),
		*NPC->GetName(), SlotIndex, *Target->GetName());
}

void UUWAttackManagerSubsystem::ReleaseAttack(AActor* NPC, AActor* Target)
{
	if (!NPC || !Target)
	{
		return;
	}

	TWeakObjectPtr<AActor> Key(Target);
	FUWAttackGrid* Grid = Grids.Find(Key);
	if (!Grid)
	{
		return;
	}

	// Find attack weight
	const int32* AttackWeightPtr = Grid->NPCAttackWeightMap.Find(NPC);
	if (!AttackWeightPtr)
	{
		return;
	}

	// Restore attack capacity (clamped to total)
	Grid->AvailableAttackCapacity = FMath::Min(Grid->AvailableAttackCapacity + *AttackWeightPtr, Grid->AttackCapacity);

	// Unlock the slot
	const int32* SlotIndexPtr = Grid->NPCSlotMap.Find(NPC);
	if (SlotIndexPtr && *SlotIndexPtr >= 0 && *SlotIndexPtr < Grid->Slots.Num())
	{
		Grid->Slots[*SlotIndexPtr].bLocked = false;
	}

	Grid->NPCAttackWeightMap.Remove(NPC);

	UE_LOG(LogUWAI, Verbose, TEXT("UWAttackManager: %s released attack against %s"),
		*NPC->GetName(), *Target->GetName());
}

FVector UUWAttackManagerSubsystem::GetSlotPosition(AActor* NPC, AActor* Target) const
{
	if (!NPC || !Target)
	{
		return FVector::ZeroVector;
	}

	const TWeakObjectPtr<AActor> Key(Target);
	const FUWAttackGrid* Grid = Grids.Find(Key);
	if (!Grid)
	{
		return FVector::ZeroVector;
	}

	const int32* SlotIndexPtr = Grid->NPCSlotMap.Find(NPC);
	if (!SlotIndexPtr || *SlotIndexPtr < 0 || *SlotIndexPtr >= Grid->Slots.Num())
	{
		return FVector::ZeroVector;
	}

	return Grid->Slots[*SlotIndexPtr].WorldPosition;
}

bool UUWAttackManagerSubsystem::HasSlot(AActor* NPC, AActor* Target) const
{
	if (!NPC || !Target)
	{
		return false;
	}

	const TWeakObjectPtr<AActor> Key(Target);
	const FUWAttackGrid* Grid = Grids.Find(Key);
	if (!Grid)
	{
		return false;
	}

	return Grid->NPCSlotMap.Contains(NPC);
}

void UUWAttackManagerSubsystem::SetDifficultyCapacities(AActor* Target, int32 NewGridCapacity, int32 NewAttackCapacity)
{
	if (!Target)
	{
		return;
	}

	FUWAttackGrid& Grid = GetOrCreateGrid(Target);

	// Calculate how much capacity is currently in use
	const int32 UsedGridCapacity = Grid.GridCapacity - Grid.AvailableGridCapacity;
	const int32 UsedAttackCapacity = Grid.AttackCapacity - Grid.AvailableAttackCapacity;

	Grid.GridCapacity = FMath::Max(NewGridCapacity, 1);
	Grid.AttackCapacity = FMath::Max(NewAttackCapacity, 1);

	// Recalculate available = new total - currently used (clamped to 0)
	Grid.AvailableGridCapacity = FMath::Max(Grid.GridCapacity - UsedGridCapacity, 0);
	Grid.AvailableAttackCapacity = FMath::Max(Grid.AttackCapacity - UsedAttackCapacity, 0);

	UE_LOG(LogUWAI, Log, TEXT("UWAttackManager: Updated capacities for %s — Grid %d/%d, Attack %d/%d"),
		*Target->GetName(),
		Grid.AvailableGridCapacity, Grid.GridCapacity,
		Grid.AvailableAttackCapacity, Grid.AttackCapacity);
}

void UUWAttackManagerSubsystem::RemoveGrid(AActor* Target)
{
	if (!Target)
	{
		return;
	}

	TWeakObjectPtr<AActor> Key(Target);
	if (Grids.Remove(Key) > 0)
	{
		UE_LOG(LogUWAI, Verbose, TEXT("UWAttackManager: Removed grid for %s"), *Target->GetName());
	}
}
