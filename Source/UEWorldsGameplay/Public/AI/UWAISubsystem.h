// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWAISubsystem.generated.h"

class AUWCharacter;
class UUWAINPCData;
class UBehaviorTree;

/**
 * UWAISubsystem - World subsystem managing NPC registration and stimulus broadcasting.
 * Provides centralized NPC tracking, spatial queries, and dialogue event routing.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWAISubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Register an NPC with its data configuration */
	UFUNCTION(BlueprintCallable, Category = "UW|AI")
	void RegisterNPC(AUWCharacter* NPC, UUWAINPCData* Data);

	/** Unregister an NPC (e.g., on death or despawn) */
	UFUNCTION(BlueprintCallable, Category = "UW|AI")
	void UnregisterNPC(AUWCharacter* NPC);

	/**
	 * Broadcast a stimulus event to NPCs within range.
	 * NPCs within Range of Location will receive the stimulus notification.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|AI")
	void BroadcastStimulus(FVector Location, float Range, FGameplayTag StimulusType, AActor* Source);

	/** Get all registered NPCs within range of a location */
	UFUNCTION(BlueprintCallable, Category = "UW|AI")
	TArray<AUWCharacter*> GetNPCsInRange(FVector Location, float Range) const;

	/** Delegate fired when dialogue is requested between an NPC and player */
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWAIDialogueRequest, AUWCharacter*, NPC, AUWCharacter*, Player, const FString&, PlayerInput);

	UPROPERTY(BlueprintAssignable)
	FUWAIDialogueRequest OnDialogueRequested;

	/** Spawn a test AI agent with the given behavior tree (for development/testing) */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Testing")
	AUWCharacter* SpawnTestAgent(TSubclassOf<AUWCharacter> AgentClass, FTransform SpawnTransform, UBehaviorTree* TestBehavior);

protected:
	/** Map of registered NPCs to their data assets */
	TMap<TWeakObjectPtr<AUWCharacter>, TObjectPtr<UUWAINPCData>> RegisteredNPCs;
};
