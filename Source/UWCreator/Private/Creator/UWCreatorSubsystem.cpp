// Copyright NALWorlds Team. All Rights Reserved.

#include "Creator/UWCreatorSubsystem.h"
#include "Creator/UWCommandHistory.h"
#include "Creator/UWCreatorCommands.h"
#include "Creator/UWWorldSerializer.h"
#include "Creator/UWSchemaGenerator.h"
#include "Creator/UWProgressiveLoader.h"
#include "Primitives/UWPrimitive.h"
#include "Core/UWSubsystem.h"
#include "EngineUtils.h"
#include "TimerManager.h"

// ============================================================================
// Lifecycle
// ============================================================================

void UUWCreatorSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	CommandHistory = NewObject<UUWCommandHistory>(this);
	UE_LOG(LogTemp, Log, TEXT("UWCreatorSubsystem: Initialized"));
}

void UUWCreatorSubsystem::Deinitialize()
{
	ManagedActors.Empty();
	CommandHistory = nullptr;
	UE_LOG(LogTemp, Log, TEXT("UWCreatorSubsystem: Deinitialized"));
	Super::Deinitialize();
}

// ============================================================================
// High-Level Operations
// ============================================================================

FString UUWCreatorSubsystem::SpawnActor(const FString& ClassPath, FVector Location, FRotator Rotation)
{
	return SpawnActor(ClassPath, Location, Rotation, TMap<FString, FUWPropertyValue>());
}

FString UUWCreatorSubsystem::SpawnActor(const FString& ClassPath, FVector Location, FRotator Rotation,
	const TMap<FString, FUWPropertyValue>& Properties)
{
	const FString ActorID = GenerateUniqueID();

	FUWActorRecord Record;
	Record.ActorID = ActorID;
	Record.DisplayName = ActorID;
	Record.ClassPath = ClassPath;
	Record.Location = Location;
	Record.Rotation = Rotation;
	Record.Scale = FVector::OneVector;
	Record.Properties = Properties;

	UUWSpawnActorCommand* Command = NewObject<UUWSpawnActorCommand>(CommandHistory);
	Command->ActorRecord = Record;

	if (!ExecuteCommand(Command))
	{
		UE_LOG(LogTemp, Warning, TEXT("UWCreatorSubsystem: Failed to spawn actor with class '%s'"), *ClassPath);
		return FString();
	}

	// Find the spawned actor by its label (the command sets ActorLabel = ActorID)
	AActor* SpawnedActor = nullptr;
	UWorld* World = GetWorld();
	if (World)
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->GetActorNameOrLabel() == ActorID)
			{
				SpawnedActor = *It;
				break;
			}
		}
	}

	if (SpawnedActor)
	{
		RegisterManagedActor(FName(*ActorID), SpawnedActor);
	}

	OnWorldChanged.Broadcast(FString::Printf(TEXT("Spawned %s (%s)"), *ActorID, *ClassPath));
	return ActorID;
}

bool UUWCreatorSubsystem::DeleteActor(const FString& ActorID)
{
	const FName IDName(*ActorID);
	const TWeakObjectPtr<AActor>* Found = ManagedActors.Find(IDName);
	if (!Found || !Found->IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("UWCreatorSubsystem: Cannot delete — actor '%s' not found in managed actors"), *ActorID);
		return false;
	}

	UUWDeleteActorCommand* Command = NewObject<UUWDeleteActorCommand>(CommandHistory);
	Command->TargetActorID = ActorID;

	if (!ExecuteCommand(Command))
	{
		return false;
	}

	UnregisterManagedActor(IDName);
	OnWorldChanged.Broadcast(FString::Printf(TEXT("Deleted %s"), *ActorID));
	return true;
}

bool UUWCreatorSubsystem::TransformActor(const FString& ActorID, FVector Location, FRotator Rotation, FVector Scale)
{
	const FName IDName(*ActorID);
	const TWeakObjectPtr<AActor>* Found = ManagedActors.Find(IDName);
	if (!Found || !Found->IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("UWCreatorSubsystem: Cannot transform — actor '%s' not found"), *ActorID);
		return false;
	}

	UUWTransformActorCommand* Command = NewObject<UUWTransformActorCommand>(CommandHistory);
	Command->TargetActorID = ActorID;
	Command->NewLocation = Location;
	Command->NewRotation = Rotation;
	Command->NewScale = Scale;

	if (!ExecuteCommand(Command))
	{
		return false;
	}

	OnWorldChanged.Broadcast(FString::Printf(TEXT("Transformed %s"), *ActorID));
	return true;
}

bool UUWCreatorSubsystem::SetActorProperty(const FString& ActorID, const FString& PropertyName, const FUWPropertyValue& Value)
{
	const FName IDName(*ActorID);
	const TWeakObjectPtr<AActor>* Found = ManagedActors.Find(IDName);
	if (!Found || !Found->IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("UWCreatorSubsystem: Cannot set property — actor '%s' not found"), *ActorID);
		return false;
	}

	UUWSetPropertyCommand* Command = NewObject<UUWSetPropertyCommand>(CommandHistory);
	Command->TargetActorID = ActorID;
	Command->PropertyName = PropertyName;
	Command->NewValue = Value;

	if (!ExecuteCommand(Command))
	{
		return false;
	}

	OnWorldChanged.Broadcast(FString::Printf(TEXT("Set %s.%s"), *ActorID, *PropertyName));
	return true;
}

bool UUWCreatorSubsystem::ConnectPrimitives(const FString& SourceID, const FString& TargetID)
{
	const FName SourceName(*SourceID);
	const FName TargetName(*TargetID);
	const TWeakObjectPtr<AActor>* FoundSource = ManagedActors.Find(SourceName);
	const TWeakObjectPtr<AActor>* FoundTarget = ManagedActors.Find(TargetName);

	if (!FoundSource || !FoundSource->IsValid() || !FoundTarget || !FoundTarget->IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("UWCreatorSubsystem: Cannot connect — source '%s' or target '%s' not found"),
			*SourceID, *TargetID);
		return false;
	}

	UUWConnectPrimitivesCommand* Command = NewObject<UUWConnectPrimitivesCommand>(CommandHistory);
	Command->SourceActorID = SourceID;
	Command->TargetActorID = TargetID;

	if (!ExecuteCommand(Command))
	{
		return false;
	}

	OnWorldChanged.Broadcast(FString::Printf(TEXT("Connected %s -> %s"), *SourceID, *TargetID));
	return true;
}

bool UUWCreatorSubsystem::ExecuteBatch(const FString& Description, const TArray<UUWCreatorCommand*>& Commands)
{
	if (Commands.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWCreatorSubsystem: ExecuteBatch called with empty command list"));
		return false;
	}

	UUWBatchCommand* BatchCommand = NewObject<UUWBatchCommand>(CommandHistory);
	BatchCommand->BatchDescription = Description;
	for (UUWCreatorCommand* Cmd : Commands)
	{
		if (Cmd)
		{
			BatchCommand->SubCommands.Add(Cmd);
		}
	}

	if (!ExecuteCommand(BatchCommand))
	{
		return false;
	}

	OnWorldChanged.Broadcast(Description);
	return true;
}

// ============================================================================
// Undo / Redo
// ============================================================================

bool UUWCreatorSubsystem::Undo()
{
	if (!CommandHistory)
	{
		return false;
	}

	const FString Description = CommandHistory->GetUndoDescription();
	if (!CommandHistory->Undo())
	{
		return false;
	}

	OnWorldChanged.Broadcast(FString::Printf(TEXT("Undo: %s"), *Description));
	return true;
}

bool UUWCreatorSubsystem::Redo()
{
	if (!CommandHistory)
	{
		return false;
	}

	const FString Description = CommandHistory->GetRedoDescription();
	if (!CommandHistory->Redo())
	{
		return false;
	}

	OnWorldChanged.Broadcast(FString::Printf(TEXT("Redo: %s"), *Description));
	return true;
}

// ============================================================================
// World Document
// ============================================================================

FUWWorldDocument UUWCreatorSubsystem::GetWorldDocument() const
{
	FUWWorldDocument Document;

	const UWorld* World = GetWorld();
	if (!World)
	{
		return Document;
	}

	Document.Metadata.WorldName = World->GetMapName();
	Document.Metadata.ModifiedAt = FDateTime::UtcNow().ToIso8601();
	Document.Metadata.FormatVersion = 1;

	// Iterate managed actors and serialize each valid one
	for (const auto& Pair : ManagedActors)
	{
		if (!Pair.Value.IsValid())
		{
			continue;
		}

		AActor* Actor = Pair.Value.Get();
		FUWActorRecord Record = UUWWorldSerializer::ActorToRecord(Actor);

		// Ensure the record uses our managed ActorID, not whatever the serializer extracted
		Record.ActorID = Pair.Key.ToString();

		Document.Actors.Add(Record);
	}

	// Extract connections between managed primitives
	for (const auto& Pair : ManagedActors)
	{
		if (!Pair.Value.IsValid())
		{
			continue;
		}

		const AUWPrimitive* SourcePrimitive = Cast<AUWPrimitive>(Pair.Value.Get());
		if (!SourcePrimitive)
		{
			continue;
		}

		for (const TSoftObjectPtr<AUWPrimitive>& ConnPtr : SourcePrimitive->ConnectedPrimitives)
		{
			const AUWPrimitive* Target = ConnPtr.Get();
			if (Target)
			{
				FUWConnectionRecord Conn;
				Conn.SourceActorID = Pair.Key.ToString();
				Conn.TargetActorID = Target->PrimitiveID.ToString();
				Conn.SignalName = TEXT("Default");
				Document.Connections.Add(Conn);
			}
		}
	}

	return Document;
}

FString UUWCreatorSubsystem::GetWorldJson() const
{
	return UUWWorldSerializer::DocumentToJson(GetWorldDocument());
}

bool UUWCreatorSubsystem::LoadWorldFromJson(const FString& JsonString)
{
	FUWWorldDocument Document;
	if (!UUWWorldSerializer::JsonToDocument(JsonString, Document))
	{
		UE_LOG(LogTemp, Warning, TEXT("UWCreatorSubsystem: Failed to parse world JSON"));
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	// Destroy all currently managed actors
	for (auto& Pair : ManagedActors)
	{
		if (Pair.Value.IsValid())
		{
			// Unregister from UUWSubsystem if primitive
			AUWPrimitive* Primitive = Cast<AUWPrimitive>(Pair.Value.Get());
			if (Primitive)
			{
				UUWSubsystem* SubSys = UUWSubsystem::Get(this);
				if (SubSys)
				{
					SubSys->UnregisterPrimitive(Primitive);
				}
			}
			Pair.Value->Destroy();
		}
	}
	ManagedActors.Empty();
	NextActorIndex = 0;

	// Clear command history since we're loading a fresh state
	if (CommandHistory)
	{
		CommandHistory->ClearHistory();
	}

	// Spawn actors from document records
	for (const FUWActorRecord& Record : Document.Actors)
	{
		AActor* SpawnedActor = UUWWorldSerializer::RecordToActor(World, Record);
		if (SpawnedActor)
		{
			const FName IDName(*Record.ActorID);
			RegisterManagedActor(IDName, SpawnedActor);

			// Track the highest index for ID generation
			FString Left, Right;
			if (Record.ActorID.Split(TEXT("_"), &Left, &Right, ESearchCase::IgnoreCase, ESearchDir::FromEnd))
			{
				if (Right.IsNumeric())
				{
					const int32 Index = FCString::Atoi(*Right) + 1;
					if (Index > NextActorIndex)
					{
						NextActorIndex = Index;
					}
				}
			}
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("UWCreatorSubsystem: Failed to spawn actor '%s' from JSON"), *Record.ActorID);
		}
	}

	// Re-establish connections
	for (const FUWConnectionRecord& Conn : Document.Connections)
	{
		AActor* SourceActor = FindActorByID(Conn.SourceActorID);
		AActor* TargetActor = FindActorByID(Conn.TargetActorID);

		AUWPrimitive* SourcePrim = Cast<AUWPrimitive>(SourceActor);
		AUWPrimitive* TargetPrim = Cast<AUWPrimitive>(TargetActor);

		if (SourcePrim && TargetPrim)
		{
			SourcePrim->ConnectedPrimitives.AddUnique(TSoftObjectPtr<AUWPrimitive>(TargetPrim));
		}
	}

	OnWorldChanged.Broadcast(TEXT("World loaded from JSON"));
	UE_LOG(LogTemp, Log, TEXT("UWCreatorSubsystem: Loaded %d actors from JSON"), ManagedActors.Num());
	return true;
}

bool UUWCreatorSubsystem::SaveWorldToFile(const FString& FilePath)
{
	const FUWWorldDocument Document = GetWorldDocument();
	if (!UUWWorldSerializer::SaveDocumentToFile(Document, FilePath))
	{
		UE_LOG(LogTemp, Warning, TEXT("UWCreatorSubsystem: Failed to save world to '%s'"), *FilePath);
		return false;
	}

	UE_LOG(LogTemp, Log, TEXT("UWCreatorSubsystem: Saved world to '%s'"), *FilePath);
	return true;
}

bool UUWCreatorSubsystem::LoadWorldFromFile(const FString& FilePath)
{
	FUWWorldDocument Document;
	if (!UUWWorldSerializer::LoadDocumentFromFile(FilePath, Document))
	{
		UE_LOG(LogTemp, Warning, TEXT("UWCreatorSubsystem: Failed to load world from '%s'"), *FilePath);
		return false;
	}

	const FString JsonString = UUWWorldSerializer::DocumentToJson(Document);
	return LoadWorldFromJson(JsonString);
}

// ============================================================================
// Schema
// ============================================================================

FString UUWCreatorSubsystem::GetSchema() const
{
	return UUWSchemaGenerator::GenerateFullSchema();
}

FString UUWCreatorSubsystem::GetClassCatalog() const
{
	return UUWSchemaGenerator::GenerateClassCatalog();
}

// ============================================================================
// Actor Queries
// ============================================================================

AActor* UUWCreatorSubsystem::FindActorByID(const FString& ActorID) const
{
	return FindActorByID(FName(*ActorID));
}

AActor* UUWCreatorSubsystem::FindActorByID(FName ActorID) const
{
	const TWeakObjectPtr<AActor>* Found = ManagedActors.Find(ActorID);
	if (Found && Found->IsValid())
	{
		return Found->Get();
	}
	return nullptr;
}

TArray<AActor*> UUWCreatorSubsystem::GetAllCreatorActors() const
{
	TArray<AActor*> Result;
	Result.Reserve(ManagedActors.Num());

	for (const auto& Pair : ManagedActors)
	{
		if (Pair.Value.IsValid())
		{
			Result.Add(Pair.Value.Get());
		}
	}

	return Result;
}

// ============================================================================
// Internal
// ============================================================================

void UUWCreatorSubsystem::RegisterManagedActor(FName ActorID, AActor* Actor)
{
	if (!Actor)
	{
		return;
	}

	ManagedActors.Add(ActorID, Actor);

	// If the actor is a UWPrimitive, set its PrimitiveID and register with UUWSubsystem
	AUWPrimitive* Primitive = Cast<AUWPrimitive>(Actor);
	if (Primitive)
	{
		Primitive->PrimitiveID = ActorID;

		UUWSubsystem* SubSys = UUWSubsystem::Get(this);
		if (SubSys)
		{
			SubSys->RegisterPrimitive(Primitive);
		}
	}

	UE_LOG(LogTemp, Verbose, TEXT("UWCreatorSubsystem: Registered managed actor '%s'"), *ActorID.ToString());
}

void UUWCreatorSubsystem::UnregisterManagedActor(FName ActorID)
{
	const TWeakObjectPtr<AActor>* Found = ManagedActors.Find(ActorID);
	if (Found && Found->IsValid())
	{
		AUWPrimitive* Primitive = Cast<AUWPrimitive>(Found->Get());
		if (Primitive)
		{
			UUWSubsystem* SubSys = UUWSubsystem::Get(this);
			if (SubSys)
			{
				SubSys->UnregisterPrimitive(Primitive);
			}
		}
	}

	ManagedActors.Remove(ActorID);
	UE_LOG(LogTemp, Verbose, TEXT("UWCreatorSubsystem: Unregistered managed actor '%s'"), *ActorID.ToString());
}

bool UUWCreatorSubsystem::ExecuteCommand(UUWCreatorCommand* Command)
{
	if (!CommandHistory || !Command)
	{
		return false;
	}

	return CommandHistory->ExecuteCommand(Command);
}

// ============================================================================
// Progressive Loading
// ============================================================================

bool UUWCreatorSubsystem::BeginLoadWorldProgressive(const FString& JsonString)
{
	FUWWorldDocument Document;
	if (!UUWWorldSerializer::JsonToDocument(JsonString, Document))
	{
		UE_LOG(LogTemp, Warning, TEXT("UWCreatorSubsystem: Failed to parse world JSON for progressive load"));
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	// Destroy all currently managed actors (same as LoadWorldFromJson)
	for (auto& Pair : ManagedActors)
	{
		if (Pair.Value.IsValid())
		{
			AUWPrimitive* Primitive = Cast<AUWPrimitive>(Pair.Value.Get());
			if (Primitive)
			{
				UUWSubsystem* SubSys = UUWSubsystem::Get(this);
				if (SubSys)
				{
					SubSys->UnregisterPrimitive(Primitive);
				}
			}
			Pair.Value->Destroy();
		}
	}
	ManagedActors.Empty();
	NextActorIndex = 0;

	if (CommandHistory)
	{
		CommandHistory->ClearHistory();
	}

	// Create and configure the progressive loader
	ProgressiveLoader = NewObject<UUWProgressiveLoader>(this);
	ProgressiveLoader->OnActorSpawnedNative.BindUObject(
		this, &UUWCreatorSubsystem::OnProgressiveActorSpawned);

	// Band 0 actors spawn immediately inside BeginLoad
	ProgressiveLoader->BeginLoad(World, Document);

	// If still loading, schedule per-frame ticks
	if (ProgressiveLoader->IsLoading())
	{
		World->GetTimerManager().SetTimerForNextTick(
			FTimerDelegate::CreateUObject(this, &UUWCreatorSubsystem::TickProgressiveLoad));
	}
	else
	{
		OnWorldChanged.Broadcast(TEXT("World loaded progressively (Band 0 only)"));
	}

	UE_LOG(LogTemp, Log, TEXT("UWCreatorSubsystem: Progressive load started (%d actors, %d remaining after Band 0)"),
		Document.Actors.Num(), ProgressiveLoader->GetRemainingCount());
	return true;
}

bool UUWCreatorSubsystem::IsProgressiveLoadActive() const
{
	return ProgressiveLoader && ProgressiveLoader->IsLoading();
}

void UUWCreatorSubsystem::TickProgressiveLoad()
{
	if (!ProgressiveLoader || !ProgressiveLoader->IsLoading())
	{
		OnWorldChanged.Broadcast(TEXT("World loaded progressively"));
		ProgressiveLoader = nullptr;
		return;
	}

	const bool bDone = ProgressiveLoader->TickLoading();

	if (bDone)
	{
		OnWorldChanged.Broadcast(TEXT("World loaded progressively"));
		UE_LOG(LogTemp, Log, TEXT("UWCreatorSubsystem: Progressive load complete (%d actors)"),
			ManagedActors.Num());
		ProgressiveLoader = nullptr;
	}
	else
	{
		// Schedule next tick
		UWorld* World = GetWorld();
		if (World)
		{
			World->GetTimerManager().SetTimerForNextTick(
				FTimerDelegate::CreateUObject(this, &UUWCreatorSubsystem::TickProgressiveLoad));
		}
	}
}

void UUWCreatorSubsystem::OnProgressiveActorSpawned(const FString& ActorID, AActor* Actor)
{
	const FName IDName(*ActorID);
	RegisterManagedActor(IDName, Actor);

	// Track highest index for ID generation
	FString Left, Right;
	if (ActorID.Split(TEXT("_"), &Left, &Right, ESearchCase::IgnoreCase, ESearchDir::FromEnd))
	{
		if (Right.IsNumeric())
		{
			const int32 Index = FCString::Atoi(*Right) + 1;
			if (Index > NextActorIndex)
			{
				NextActorIndex = Index;
			}
		}
	}
}

FString UUWCreatorSubsystem::GenerateUniqueID(const FString& Prefix)
{
	FString CandidateID;
	do
	{
		CandidateID = FString::Printf(TEXT("%s_%d"), *Prefix, NextActorIndex++);
	}
	while (ManagedActors.Contains(FName(*CandidateID)));

	return CandidateID;
}
