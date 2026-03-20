// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Actions/UWAction.h"
#include "GameplayTagContainer.h"
#include "UWActionTypes.generated.h"

// ============================================================================
// Send Signal — broadcast signal to a target primitive via the signal system
// ============================================================================

/** Send a named signal to a target primitive. */
UCLASS(DisplayName = "Send Signal")
class UEWORLDSCORE_API UUWAction_SendSignal : public UUWAction
{
	GENERATED_BODY()

public:
	/** Target primitive's actor ID */
	UPROPERTY(EditAnywhere, Category = "UW Actions")
	FString TargetActorID;

	/** Signal name to send */
	UPROPERTY(EditAnywhere, Category = "UW Actions")
	FName SignalName = NAME_None;

	/** Optional float value */
	UPROPERTY(EditAnywhere, Category = "UW Actions")
	float SignalValue = 0.0f;

	/** Optional bool value */
	UPROPERTY(EditAnywhere, Category = "UW Actions")
	bool bSignalBool = true;

	virtual void Execute_Implementation(AActor* Context) override;
	virtual FString GetDescription() const override;
};

// ============================================================================
// Set Property — set a numeric UPROPERTY on the context actor
// ============================================================================

UENUM(BlueprintType)
enum class EUWPropertySetMode : uint8
{
	/** Set property to Value */
	Set,
	/** Add Value to current property */
	Add,
	/** Multiply current property by Value */
	Multiply
};

/** Set or modify a named float UPROPERTY on the context actor. */
UCLASS(DisplayName = "Set Property")
class UEWORLDSCORE_API UUWAction_SetProperty : public UUWAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "UW Actions")
	FName PropertyName;

	UPROPERTY(EditAnywhere, Category = "UW Actions")
	EUWPropertySetMode Mode = EUWPropertySetMode::Set;

	UPROPERTY(EditAnywhere, Category = "UW Actions")
	float Value = 0.0f;

	virtual void Execute_Implementation(AActor* Context) override;
	virtual FString GetDescription() const override;
};

// ============================================================================
// Broadcast Message — send a GameplayMessage on a tag channel
// ============================================================================

/** Broadcast a GameplayMessage via the message subsystem. */
UCLASS(DisplayName = "Broadcast Message")
class UEWORLDSCORE_API UUWAction_BroadcastMessage : public UUWAction
{
	GENERATED_BODY()

public:
	/** Message channel tag */
	UPROPERTY(EditAnywhere, Category = "UW Actions")
	FGameplayTag Channel;

	virtual void Execute_Implementation(AActor* Context) override;
	virtual FString GetDescription() const override;
};

// ============================================================================
// Spawn Actor — spawn an actor from a class path
// ============================================================================

/** Spawn an actor at a location relative to the context actor. */
UCLASS(DisplayName = "Spawn Actor")
class UEWORLDSCORE_API UUWAction_SpawnActor : public UUWAction
{
	GENERATED_BODY()

public:
	/** Class path (e.g., "/Script/UWObjects.UWPickup") */
	UPROPERTY(EditAnywhere, Category = "UW Actions")
	FString ClassPath;

	/** Offset from context actor's location */
	UPROPERTY(EditAnywhere, Category = "UW Actions")
	FVector LocationOffset = FVector::ZeroVector;

	virtual void Execute_Implementation(AActor* Context) override;
	virtual FString GetDescription() const override;
};

// ============================================================================
// Delay — execute a sub-action after N seconds
// ============================================================================

/** Execute a sub-action after a delay. */
UCLASS(DisplayName = "Delay")
class UEWORLDSCORE_API UUWAction_Delay : public UUWAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "UW Actions", meta = (ClampMin = "0.0"))
	float DelaySeconds = 1.0f;

	UPROPERTY(EditAnywhere, Instanced, Category = "UW Actions")
	TObjectPtr<UUWAction> Action;

	virtual void Execute_Implementation(AActor* Context) override;
	virtual FString GetDescription() const override;
};

// ============================================================================
// Sequence — execute sub-actions in order
// ============================================================================

/** Execute multiple sub-actions in sequence. */
UCLASS(DisplayName = "Sequence")
class UEWORLDSCORE_API UUWAction_Sequence : public UUWAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Instanced, Category = "UW Actions")
	TArray<TObjectPtr<UUWAction>> Actions;

	virtual void Execute_Implementation(AActor* Context) override;
	virtual FString GetDescription() const override;
};
