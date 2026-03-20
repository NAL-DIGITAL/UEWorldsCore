// Copyright NALWorlds Team. All Rights Reserved.

#include "Creator/UWProgressiveLoader.h"
#include "Creator/UWWorldSerializer.h"
#include "Primitives/UWPrimitive.h"

// ============================================================================
// Band Classification
// ============================================================================

int32 UUWProgressiveLoader::GetBandForPriority(float Priority)
{
	// Priority 0 means "unknown" — treat as Band 0 (immediate)
	if (Priority <= 0.f || Priority <= Band0Radius)
	{
		return 0;
	}
	if (Priority <= Band1Radius)
	{
		return 1;
	}
	if (Priority <= Band2Radius)
	{
		return 2;
	}
	return 3;
}

int32 UUWProgressiveLoader::GetActorsPerFrameForBand(int32 Band)
{
	switch (Band)
	{
	case 0:  return MAX_int32; // Band 0 is fully synchronous
	case 1:  return Band1ActorsPerFrame;
	case 2:  return Band2ActorsPerFrame;
	default: return Band3ActorsPerFrame;
	}
}

// ============================================================================
// Spawn Priority Computation
// ============================================================================

void UUWProgressiveLoader::ComputeSpawnPriorities()
{
	// Find spawn location from the document
	FVector SpawnLocation = FVector::ZeroVector;
	bool bFoundSpawn = false;

	for (const FUWActorRecord& Record : PendingDocument.Actors)
	{
		if (Record.ClassPath.Contains(TEXT("PlayerStart")))
		{
			SpawnLocation = Record.Location;
			bFoundSpawn = true;
			break;
		}
	}

	if (!bFoundSpawn)
	{
		// No spawn point — all priorities stay 0 (Band 0, immediate spawn)
		return;
	}

	// Compute distance for any actor that doesn't have a precomputed priority
	for (FUWActorRecord& Record : PendingDocument.Actors)
	{
		if (Record.SpawnPriority <= 0.f)
		{
			Record.SpawnPriority = FVector::Dist(Record.Location, SpawnLocation);
		}
	}
}

// ============================================================================
// Actor Spawning
// ============================================================================

AActor* UUWProgressiveLoader::SpawnActorFromRecord(const FUWActorRecord& Record)
{
	if (!TargetWorld)
	{
		return nullptr;
	}
	return UUWWorldSerializer::RecordToActor(TargetWorld, Record);
}

// ============================================================================
// BeginLoad
// ============================================================================

void UUWProgressiveLoader::BeginLoad(UWorld* World, const FUWWorldDocument& Document)
{
	TargetWorld = World;
	PendingDocument = Document;
	SpawnedActors.Empty();
	CurrentIndex = 0;
	bIsLoading = true;
	LastBroadcastBand = -1;

	// Compute priorities for actors that don't have them
	ComputeSpawnPriorities();

	// Sort by priority (nearest first)
	PendingDocument.Actors.Sort([](const FUWActorRecord& A, const FUWActorRecord& B) {
		return A.SpawnPriority < B.SpawnPriority;
	});

	TotalActors = PendingDocument.Actors.Num();
	SpawnedActors.Reserve(TotalActors);

	// Spawn Band 0 immediately (synchronous)
	while (CurrentIndex < TotalActors)
	{
		const FUWActorRecord& Record = PendingDocument.Actors[CurrentIndex];
		if (GetBandForPriority(Record.SpawnPriority) > 0)
		{
			break; // Past Band 0
		}

		AActor* Actor = SpawnActorFromRecord(Record);
		if (Actor)
		{
			SpawnedActors.Add(Record.ActorID, Actor);
			OnActorSpawnedNative.ExecuteIfBound(Record.ActorID, Actor);
		}
		CurrentIndex++;
	}

	if (CurrentIndex > 0)
	{
		LastBroadcastBand = 0;
		OnBandComplete.Broadcast(0);
	}

	// If everything was Band 0, finalize now
	if (CurrentIndex >= TotalActors)
	{
		FinalizeParentAttachments();
		FinalizeConnections();
		bIsLoading = false;
		OnLoadComplete.Broadcast();
	}
}

// ============================================================================
// TickLoading
// ============================================================================

bool UUWProgressiveLoader::TickLoading()
{
	if (!bIsLoading || CurrentIndex >= TotalActors)
	{
		return true;
	}

	// Determine band and budget for this tick
	const float CurrentPriority = PendingDocument.Actors[CurrentIndex].SpawnPriority;
	const int32 CurrentBand = GetBandForPriority(CurrentPriority);
	const int32 MaxThisTick = GetActorsPerFrameForBand(CurrentBand);

	int32 SpawnedThisTick = 0;
	while (CurrentIndex < TotalActors && SpawnedThisTick < MaxThisTick)
	{
		const FUWActorRecord& Record = PendingDocument.Actors[CurrentIndex];
		const int32 ActorBand = GetBandForPriority(Record.SpawnPriority);

		// Stop at band boundary — resume next tick with the new band's budget
		if (ActorBand > CurrentBand)
		{
			break;
		}

		AActor* Actor = SpawnActorFromRecord(Record);
		if (Actor)
		{
			SpawnedActors.Add(Record.ActorID, Actor);
			OnActorSpawnedNative.ExecuteIfBound(Record.ActorID, Actor);
		}
		CurrentIndex++;
		SpawnedThisTick++;
	}

	// Broadcast band completion events
	if (CurrentIndex < TotalActors)
	{
		const int32 NextBand = GetBandForPriority(PendingDocument.Actors[CurrentIndex].SpawnPriority);
		for (int32 Band = LastBroadcastBand + 1; Band < NextBand; Band++)
		{
			OnBandComplete.Broadcast(Band);
		}
		LastBroadcastBand = FMath::Max(LastBroadcastBand, NextBand - 1);
	}

	// All done?
	if (CurrentIndex >= TotalActors)
	{
		FinalizeParentAttachments();
		FinalizeConnections();
		bIsLoading = false;

		// Broadcast remaining band completions
		for (int32 Band = LastBroadcastBand + 1; Band <= 3; Band++)
		{
			OnBandComplete.Broadcast(Band);
		}

		OnLoadComplete.Broadcast();
		return true;
	}

	return false;
}

// ============================================================================
// Finalization
// ============================================================================

void UUWProgressiveLoader::FinalizeParentAttachments()
{
	for (const FUWActorRecord& Record : PendingDocument.Actors)
	{
		if (Record.ParentActorID.IsEmpty())
		{
			continue;
		}

		AActor** ChildPtr = SpawnedActors.Find(Record.ActorID);
		AActor** ParentPtr = SpawnedActors.Find(Record.ParentActorID);
		if (ChildPtr && ParentPtr && *ChildPtr && *ParentPtr)
		{
			(*ChildPtr)->AttachToActor(*ParentPtr, FAttachmentTransformRules::KeepWorldTransform);
		}
	}
}

void UUWProgressiveLoader::FinalizeConnections()
{
	for (const FUWConnectionRecord& Conn : PendingDocument.Connections)
	{
		AActor** SourcePtr = SpawnedActors.Find(Conn.SourceActorID);
		AActor** TargetPtr = SpawnedActors.Find(Conn.TargetActorID);
		if (!SourcePtr || !TargetPtr || !*SourcePtr || !*TargetPtr)
		{
			UE_LOG(LogTemp, Warning,
				TEXT("UWProgressiveLoader: Connection '%s' -> '%s' references missing actor(s)"),
				*Conn.SourceActorID, *Conn.TargetActorID);
			continue;
		}

		AUWPrimitive* SourcePrim = Cast<AUWPrimitive>(*SourcePtr);
		AUWPrimitive* TargetPrim = Cast<AUWPrimitive>(*TargetPtr);
		if (SourcePrim && TargetPrim)
		{
			SourcePrim->ConnectedPrimitives.AddUnique(TargetPrim);
		}
	}
}

// ============================================================================
// Queries
// ============================================================================

int32 UUWProgressiveLoader::GetRemainingCount() const
{
	return FMath::Max(0, TotalActors - CurrentIndex);
}

float UUWProgressiveLoader::GetProgress() const
{
	if (TotalActors <= 0)
	{
		return 1.0f;
	}
	return static_cast<float>(CurrentIndex) / static_cast<float>(TotalActors);
}
