// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creator/UWWorldFormat.h"
#include "UWCreatorCommands.generated.h"

/**
 * Base class for all creator commands. Supports execute/undo.
 */
UCLASS(Abstract, BlueprintType)
class UWCREATOR_API UUWCreatorCommand : public UObject
{
	GENERATED_BODY()

public:
	virtual bool Execute(UWorld* World) PURE_VIRTUAL(UUWCreatorCommand::Execute, return false;)
	virtual bool Undo(UWorld* World) PURE_VIRTUAL(UUWCreatorCommand::Undo, return false;)
	virtual FString GetDescription() const PURE_VIRTUAL(UUWCreatorCommand::GetDescription, return TEXT("");)

	UPROPERTY()
	FDateTime ExecutedAt;
};

/** Spawn an actor from a record */
UCLASS()
class UWCREATOR_API UUWSpawnActorCommand : public UUWCreatorCommand
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FUWActorRecord ActorRecord;

	virtual bool Execute(UWorld* World) override;
	virtual bool Undo(UWorld* World) override;
	virtual FString GetDescription() const override;

private:
	TWeakObjectPtr<AActor> SpawnedActor;
};

/** Delete an actor */
UCLASS()
class UWCREATOR_API UUWDeleteActorCommand : public UUWCreatorCommand
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FString TargetActorID;

	virtual bool Execute(UWorld* World) override;
	virtual bool Undo(UWorld* World) override;
	virtual FString GetDescription() const override;

private:
	UPROPERTY()
	FUWActorRecord SavedRecord;
};

/** Transform an actor */
UCLASS()
class UWCREATOR_API UUWTransformActorCommand : public UUWCreatorCommand
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FString TargetActorID;

	UPROPERTY()
	FVector NewLocation;

	UPROPERTY()
	FRotator NewRotation;

	UPROPERTY()
	FVector NewScale;

	virtual bool Execute(UWorld* World) override;
	virtual bool Undo(UWorld* World) override;
	virtual FString GetDescription() const override;

private:
	FVector OldLocation;
	FRotator OldRotation;
	FVector OldScale;
};

/** Set a property value on an actor */
UCLASS()
class UWCREATOR_API UUWSetPropertyCommand : public UUWCreatorCommand
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FString TargetActorID;

	UPROPERTY()
	FString PropertyName;

	UPROPERTY()
	FUWPropertyValue NewValue;

	virtual bool Execute(UWorld* World) override;
	virtual bool Undo(UWorld* World) override;
	virtual FString GetDescription() const override;

private:
	UPROPERTY()
	FUWPropertyValue OldValue;
};

/** Connect two primitives */
UCLASS()
class UWCREATOR_API UUWConnectPrimitivesCommand : public UUWCreatorCommand
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FString SourceActorID;

	UPROPERTY()
	FString TargetActorID;

	virtual bool Execute(UWorld* World) override;
	virtual bool Undo(UWorld* World) override;
	virtual FString GetDescription() const override;
};

/** Batch command — wraps multiple commands as one undo unit */
UCLASS()
class UWCREATOR_API UUWBatchCommand : public UUWCreatorCommand
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FString BatchDescription;

	UPROPERTY()
	TArray<TObjectPtr<UUWCreatorCommand>> SubCommands;

	virtual bool Execute(UWorld* World) override;
	virtual bool Undo(UWorld* World) override;
	virtual FString GetDescription() const override;
};
