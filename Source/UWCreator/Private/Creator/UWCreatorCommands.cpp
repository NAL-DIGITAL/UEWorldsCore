// Copyright NALWorlds Team. All Rights Reserved.

#include "Creator/UWCreatorCommands.h"
#include "Core/UWPropertySecurity.h"
#include "Primitives/UWPrimitive.h"
#include "EngineUtils.h"

static AActor* FindActorByLabel(UWorld* World, const FString& Label)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->GetActorNameOrLabel() == Label)
		{
			return *It;
		}
	}
	return nullptr;
}

// ---------- Spawn helpers ----------

static AActor* SpawnActorFromRecord(UWorld* World, const FUWActorRecord& Record)
{
	if (!World)
	{
		return nullptr;
	}

	UClass* ActorClass = StaticLoadClass(AActor::StaticClass(), nullptr, *Record.ClassPath);
	if (!ActorClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWSpawnActorCommand: Failed to load class '%s'"), *Record.ClassPath);
		return nullptr;
	}

	FTransform SpawnTransform(Record.Rotation, Record.Location, Record.Scale);
	AActor* NewActor = World->SpawnActorDeferred<AActor>(ActorClass, SpawnTransform);
	if (!NewActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWSpawnActorCommand: SpawnActorDeferred failed for class '%s'"), *Record.ClassPath);
		return nullptr;
	}

	// Apply tags if the actor is a UWPrimitive
	AUWPrimitive* Primitive = Cast<AUWPrimitive>(NewActor);
	if (Primitive)
	{
		Primitive->PrimitiveTags = Record.Tags;
	}

#if WITH_EDITOR
	NewActor->SetActorLabel(Record.ActorID);
#endif
	NewActor->FinishSpawning(SpawnTransform);

	return NewActor;
}

static void SnapshotActorToRecord(AActor* Actor, FUWActorRecord& OutRecord)
{
	if (!Actor)
	{
		return;
	}

	OutRecord.ActorID = Actor->GetActorNameOrLabel();
	OutRecord.ClassPath = Actor->GetClass()->GetPathName();
	OutRecord.Location = Actor->GetActorLocation();
	OutRecord.Rotation = Actor->GetActorRotation();
	OutRecord.Scale = Actor->GetActorScale3D();

	AUWPrimitive* Primitive = Cast<AUWPrimitive>(Actor);
	if (Primitive)
	{
		OutRecord.Tags = Primitive->PrimitiveTags;
	}
}

// =====================================================================
// UUWSpawnActorCommand
// =====================================================================

bool UUWSpawnActorCommand::Execute(UWorld* World)
{
	AActor* NewActor = SpawnActorFromRecord(World, ActorRecord);
	if (!NewActor)
	{
		return false;
	}
	SpawnedActor = NewActor;
	return true;
}

bool UUWSpawnActorCommand::Undo(UWorld* World)
{
	if (!SpawnedActor.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("UWSpawnActorCommand::Undo: Spawned actor is no longer valid"));
		return false;
	}
	SpawnedActor->Destroy();
	SpawnedActor.Reset();
	return true;
}

FString UUWSpawnActorCommand::GetDescription() const
{
	return FString::Printf(TEXT("Spawn %s (%s)"), *ActorRecord.ActorID, *ActorRecord.ClassPath);
}

// =====================================================================
// UUWDeleteActorCommand
// =====================================================================

bool UUWDeleteActorCommand::Execute(UWorld* World)
{
	AActor* Actor = FindActorByLabel(World, TargetActorID);
	if (!Actor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWDeleteActorCommand: Actor '%s' not found"), *TargetActorID);
		return false;
	}

	// Snapshot before destroying
	SnapshotActorToRecord(Actor, SavedRecord);

	Actor->Destroy();
	return true;
}

bool UUWDeleteActorCommand::Undo(UWorld* World)
{
	AActor* RestoredActor = SpawnActorFromRecord(World, SavedRecord);
	if (!RestoredActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWDeleteActorCommand::Undo: Failed to respawn actor '%s'"), *SavedRecord.ActorID);
		return false;
	}
	return true;
}

FString UUWDeleteActorCommand::GetDescription() const
{
	return FString::Printf(TEXT("Delete %s"), *TargetActorID);
}

// =====================================================================
// UUWTransformActorCommand
// =====================================================================

bool UUWTransformActorCommand::Execute(UWorld* World)
{
	AActor* Actor = FindActorByLabel(World, TargetActorID);
	if (!Actor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWTransformActorCommand: Actor '%s' not found"), *TargetActorID);
		return false;
	}

	// Save old transform for undo
	OldLocation = Actor->GetActorLocation();
	OldRotation = Actor->GetActorRotation();
	OldScale = Actor->GetActorScale3D();

	// Apply new transform
	Actor->SetActorLocation(NewLocation);
	Actor->SetActorRotation(NewRotation);
	Actor->SetActorScale3D(NewScale);
	return true;
}

bool UUWTransformActorCommand::Undo(UWorld* World)
{
	AActor* Actor = FindActorByLabel(World, TargetActorID);
	if (!Actor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWTransformActorCommand::Undo: Actor '%s' not found"), *TargetActorID);
		return false;
	}

	Actor->SetActorLocation(OldLocation);
	Actor->SetActorRotation(OldRotation);
	Actor->SetActorScale3D(OldScale);
	return true;
}

FString UUWTransformActorCommand::GetDescription() const
{
	return FString::Printf(TEXT("Transform %s"), *TargetActorID);
}

// =====================================================================
// UUWSetPropertyCommand
// =====================================================================

bool UUWSetPropertyCommand::Execute(UWorld* World)
{
	AActor* Actor = FindActorByLabel(World, TargetActorID);
	if (!Actor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWSetPropertyCommand: Actor '%s' not found"), *TargetActorID);
		return false;
	}

	FProperty* Property = FindFProperty<FProperty>(Actor->GetClass(), *PropertyName);
	if (!Property)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWSetPropertyCommand: Property '%s' not found on actor '%s'"), *PropertyName, *TargetActorID);
		return false;
	}

	// --- Security filter: validate the property is safe to write via HTTP API ---
	const bool bHasAuthority = Actor->HasAuthority();
	FString BlockReason;
	if (!FUWPropertySecurity::IsPropertyWritable(Property, Actor, bHasAuthority, BlockReason))
	{
		UE_LOG(LogTemp, Warning, TEXT("UWSetPropertyCommand: BLOCKED write to '%s.%s' (actor '%s'): %s"),
			*Actor->GetClass()->GetName(), *PropertyName, *TargetActorID, *BlockReason);
		return false;
	}

	void* PropertyAddr = Property->ContainerPtrToValuePtr<void>(Actor);

	// Save old value
	FString OldValueStr;
	Property->ExportTextItem_Direct(OldValueStr, PropertyAddr, nullptr, Actor, PPF_None);
	OldValue.Type = NewValue.Type;
	OldValue.StringValue = OldValueStr;

	// Set new value
	const TCHAR* ImportResult = Property->ImportText_Direct(*NewValue.StringValue, PropertyAddr, Actor, PPF_None);
	if (!ImportResult)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWSetPropertyCommand: Failed to import value '%s' for property '%s'"), *NewValue.StringValue, *PropertyName);
		return false;
	}

	return true;
}

bool UUWSetPropertyCommand::Undo(UWorld* World)
{
	AActor* Actor = FindActorByLabel(World, TargetActorID);
	if (!Actor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWSetPropertyCommand::Undo: Actor '%s' not found"), *TargetActorID);
		return false;
	}

	FProperty* Property = FindFProperty<FProperty>(Actor->GetClass(), *PropertyName);
	if (!Property)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWSetPropertyCommand::Undo: Property '%s' not found on actor '%s'"), *PropertyName, *TargetActorID);
		return false;
	}

	void* PropertyAddr = Property->ContainerPtrToValuePtr<void>(Actor);
	const TCHAR* ImportResult = Property->ImportText_Direct(*OldValue.StringValue, PropertyAddr, Actor, PPF_None);
	if (!ImportResult)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWSetPropertyCommand::Undo: Failed to restore value for property '%s'"), *PropertyName);
		return false;
	}

	return true;
}

FString UUWSetPropertyCommand::GetDescription() const
{
	return FString::Printf(TEXT("Set %s.%s"), *TargetActorID, *PropertyName);
}

// =====================================================================
// UUWConnectPrimitivesCommand
// =====================================================================

bool UUWConnectPrimitivesCommand::Execute(UWorld* World)
{
	AActor* SourceActor = FindActorByLabel(World, SourceActorID);
	AActor* TargetActor = FindActorByLabel(World, TargetActorID);

	if (!SourceActor || !TargetActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWConnectPrimitivesCommand: Source '%s' or Target '%s' not found"),
			*SourceActorID, *TargetActorID);
		return false;
	}

	AUWPrimitive* SourcePrimitive = Cast<AUWPrimitive>(SourceActor);
	AUWPrimitive* TargetPrimitive = Cast<AUWPrimitive>(TargetActor);

	if (!SourcePrimitive || !TargetPrimitive)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWConnectPrimitivesCommand: Source '%s' or Target '%s' is not a UWPrimitive"),
			*SourceActorID, *TargetActorID);
		return false;
	}

	SourcePrimitive->ConnectedPrimitives.AddUnique(TargetPrimitive);
	return true;
}

bool UUWConnectPrimitivesCommand::Undo(UWorld* World)
{
	AActor* SourceActor = FindActorByLabel(World, SourceActorID);
	AActor* TargetActor = FindActorByLabel(World, TargetActorID);

	if (!SourceActor || !TargetActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWConnectPrimitivesCommand::Undo: Source '%s' or Target '%s' not found"),
			*SourceActorID, *TargetActorID);
		return false;
	}

	AUWPrimitive* SourcePrimitive = Cast<AUWPrimitive>(SourceActor);
	AUWPrimitive* TargetPrimitive = Cast<AUWPrimitive>(TargetActor);

	if (!SourcePrimitive || !TargetPrimitive)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWConnectPrimitivesCommand::Undo: Source '%s' or Target '%s' is not a UWPrimitive"),
			*SourceActorID, *TargetActorID);
		return false;
	}

	SourcePrimitive->ConnectedPrimitives.Remove(TargetPrimitive);
	return true;
}

FString UUWConnectPrimitivesCommand::GetDescription() const
{
	return FString::Printf(TEXT("Connect %s -> %s"), *SourceActorID, *TargetActorID);
}

// =====================================================================
// UUWBatchCommand
// =====================================================================

bool UUWBatchCommand::Execute(UWorld* World)
{
	for (int32 i = 0; i < SubCommands.Num(); ++i)
	{
		if (!SubCommands[i] || !SubCommands[i]->Execute(World))
		{
			UE_LOG(LogTemp, Warning, TEXT("UWBatchCommand: SubCommand %d failed, undoing previous commands"), i);

			// Undo all previously executed commands in reverse order
			for (int32 j = i - 1; j >= 0; --j)
			{
				if (SubCommands[j])
				{
					SubCommands[j]->Undo(World);
				}
			}
			return false;
		}
	}
	return true;
}

bool UUWBatchCommand::Undo(UWorld* World)
{
	// Undo all sub-commands in reverse order
	for (int32 i = SubCommands.Num() - 1; i >= 0; --i)
	{
		if (SubCommands[i])
		{
			if (!SubCommands[i]->Undo(World))
			{
				UE_LOG(LogTemp, Warning, TEXT("UWBatchCommand::Undo: SubCommand %d failed to undo"), i);
				return false;
			}
		}
	}
	return true;
}

FString UUWBatchCommand::GetDescription() const
{
	if (!BatchDescription.IsEmpty())
	{
		return BatchDescription;
	}
	return FString::Printf(TEXT("Batch (%d commands)"), SubCommands.Num());
}
