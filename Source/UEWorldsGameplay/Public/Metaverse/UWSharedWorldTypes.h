// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWSharedWorldTypes.generated.h"

/** Connection state for shared world coordination */
UENUM(BlueprintType)
enum class EUWSharedConnectionState : uint8
{
	Disconnected,
	Connecting,
	Connected,
	Error
};

/** State of a shared actor replicated across instances */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWSharedActorState
{
	GENERATED_BODY()

	/** Unique identifier for this shared actor across all instances */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|SharedWorld")
	FName SharedActorID;

	/** Class of the actor to spawn/sync */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|SharedWorld")
	TSubclassOf<AActor> ActorClass;

	/** World transform of the shared actor */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|SharedWorld")
	FTransform Transform;

	/** Gameplay tags describing current state */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|SharedWorld")
	FGameplayTagContainer StateTags;

	/** Serialized custom state (property bag) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|SharedWorld")
	TArray<uint8> CustomState;
};
