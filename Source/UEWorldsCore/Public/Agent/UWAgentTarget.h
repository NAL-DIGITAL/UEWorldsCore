// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWAgentTarget.generated.h"

class ACharacter;
class APlayerController;
/**
 * Resolves the target actor for agent commands.
 * If actor_id param is provided -> find that specific actor.
 * If empty -> default to local player's pawn.
 * This makes ALL commands work for both player control and NPC AI.
 */
UCLASS()
class UEWORLDSCORE_API UUWAgentTarget : public UObject
{
	GENERATED_BODY()
public:
	/** Resolve target: actor_id param -> specific actor, empty -> player pawn */
	static AActor* Resolve(UWorld* World, const FString& ActorId = TEXT(""));

	/** Resolve as Character (returns nullptr if actor is not a character) */
	static ACharacter* ResolveCharacter(UWorld* World, const FString& ActorId = TEXT(""));

	/** Get player controller for the target (nullptr for NPCs) */
	static APlayerController* ResolveController(UWorld* World, const FString& ActorId = TEXT(""));

	/** Find any actor by ID/name/label in the world.
	 *  Search order: exact GetName(), ActorLabel, PrimitiveID, substring fallback. */
	static AActor* FindActorById(UWorld* World, const FString& ActorId);

	/** Get AbilitySystemComponent from actor as generic component (if available).
	 *  Returns UActorComponent* to avoid hard GAS dependency. Use FindFunction/ProcessEvent on it. */
	static UActorComponent* GetASC(AActor* Actor);

	/** Get component by class name (soft reference, no hard dependency) */
	template<typename T>
	static T* GetComponent(AActor* Actor)
	{
		return Actor ? Actor->FindComponentByClass<T>() : nullptr;
	}

	/** Calculate distance between two actors */
	static float GetDistance(AActor* A, AActor* B);

	/** Check if target is alive (has health > 0) */
	static bool IsAlive(AActor* Actor);

	/** Check if actor is in range of another */
	static bool IsInRange(AActor* Source, AActor* Target, float Range);

	/** Get actor's forward vector direction */
	static FVector GetForward(AActor* Actor);

	/** Make actor look at target location */
	static void LookAt(AActor* Actor, const FVector& Target);
};
