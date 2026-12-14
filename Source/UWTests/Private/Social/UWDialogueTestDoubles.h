// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dialogue/UWDialogueComponent.h"
#include "Dialogue/UWDialogueTypes.h"
#include "UWDialogueTestDoubles.generated.h"

class UUWDialogueTree;

/**
 * Records the dialogue component's four events in the order they arrive.
 *
 * The events are BlueprintAssignable, so they are dynamic multicast delegates and only
 * bind to a UFUNCTION on a UObject - a lambda cannot be attached. That is not an obstacle
 * worth working around: a UI listener is exactly a UObject with these four handlers, so
 * the double is the same shape as the real consumer.
 */
UCLASS()
class UUWDialogueJournal : public UObject
{
	GENERATED_BODY()

public:
	/** One line per event, in arrival order. */
	UPROPERTY()
	TArray<FString> Entries;

	UFUNCTION()
	void HandleStarted(AActor* NPCActor, AActor* PlayerActor, UUWDialogueTree* DialogueTree)
	{
		Entries.Add(TEXT("started"));
	}

	UFUNCTION()
	void HandleNodeEntered(AActor* NPCActor, AActor* PlayerActor, UUWDialogueTree* DialogueTree, FName NodeID)
	{
		Entries.Add(FString::Printf(TEXT("node:%s"), *NodeID.ToString()));
	}

	UFUNCTION()
	void HandleResponseSelected(AActor* NPCActor, AActor* PlayerActor, FName NodeID, int32 ResponseIndex)
	{
		Entries.Add(FString::Printf(TEXT("response:%d"), ResponseIndex));
	}

	UFUNCTION()
	void HandleEnded(AActor* NPCActor, AActor* PlayerActor)
	{
		Entries.Add(TEXT("ended"));
	}
};

/**
 * A dialogue component whose tick can be driven by hand.
 *
 * Facing is a per-frame turn, and a UWorld::CreateWorld world that never began play runs
 * no component ticks at all - so a test that wants to watch the NPC turn has to step the
 * component itself. TickComponent is protected, which is exactly what a subclass is for.
 */
UCLASS()
class UUWDialogueComponentProbe : public UUWDialogueComponent
{
	GENERATED_BODY()

public:
	/** One frame of the component's own tick, whatever the world is doing. */
	void Step(float DeltaSeconds)
	{
		TickComponent(DeltaSeconds, LEVELTICK_All, nullptr);
	}
};
