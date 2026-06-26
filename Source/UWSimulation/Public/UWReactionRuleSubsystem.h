// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWReactionRuleSubsystem — universal event-condition-action engine.
// Subscribes to UW.Event.* messages on the GameplayMessageSubsystem and
// fires matching FUWReactionDef rules (effects, tag replacements, witness appraisal).
// See docs/architecture/universal-simulation-architecture.md section 6.3.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "UWSimulationTypes.h"
#include "UWReactionRuleSubsystem.generated.h"

class UDataTable;

/** Wrapper struct so we can store TArray<int32> inside a UPROPERTY TMap. */
USTRUCT()
struct FUWReactionIndexBucket
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<int32> Indices;
};

/**
 * World subsystem that listens on UW.Event.* via GameplayMessageSubsystem
 * and applies matching FUWReactionDef rules.
 *
 * Inverted index (TriggerEventTag -> rule indices) keeps matching cost O(matches).
 * Server-authoritative.
 */
UCLASS()
class UWSIMULATION_API UUWReactionRuleSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	//~ Begin USubsystem
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	//~ End USubsystem

	/** Load reactions from a DataTable. Rows must be FUWReactionDef. */
	UFUNCTION(BlueprintCallable, Category = "Reaction")
	void LoadReactionsFromTable(UDataTable* ReactionTable);

	/** Register a single reaction at runtime (e.g., from Lua / AI editor). */
	void RegisterReaction(const FUWReactionDef& Def);

	/** Manually fire an event. Normally called automatically from the message bus. */
	UFUNCTION(BlueprintCallable, Category = "Reaction")
	void TriggerEvent(FGameplayTag EventTag, AActor* Source, AActor* Target, const FVector& Location);

	/** Collect all reactions registered for a particular event tag. */
	void GetReactionsForEvent(FGameplayTag EventTag, TArray<FUWReactionDef>& OutDefs) const;

protected:
	/** Subscribe to UW.Event.* on the GameplayMessageSubsystem. */
	void SubscribeToMessages();

	/** Unsubscribe all listener handles. */
	void UnsubscribeFromMessages();

	/** Message handler for incoming FUWReactionMessage broadcasts. */
	void OnReactionMessage(FGameplayTag EventTag, const FUWReactionMessage& Message);

	/** Evaluate Source/Target/Environment queries + temperature gate. */
	bool EvaluatePreconditions(const FUWReactionDef& Def, AActor* Source, AActor* Target, const FVector& Loc) const;

	/** Apply effects, tag replacements, cue, then witness appraisal. */
	void ApplyReaction(const FUWReactionDef& Def, AActor* Source, AActor* Target, const FVector& Loc);

	/** Rebroadcast UW.Event.ReactionFired with appraisal payload for emotion components to listen on. */
	void BroadcastWitnessAppraisal(const FUWReactionDef& Def, AActor* Source, AActor* Target, const FVector& Loc);

	/** Query temperature at a location via ThermoForge (optional). Returns 20°C if unavailable. */
	float QueryTemperatureAt(const FVector& Location) const;

	/** Rebuild the EventTag -> indices inverted index. */
	void RebuildIndex();

private:
	/** Inverted index for O(matches) lookup. */
	UPROPERTY()
	TMap<FGameplayTag, FUWReactionIndexBucket> EventIndex;

	/** All registered reaction defs. */
	UPROPERTY()
	TArray<FUWReactionDef> AllReactions;

	/** Listener handles from GameplayMessageSubsystem (one per subscribed root tag). */
	TArray<FGameplayMessageListenerHandle> ListenerHandles;
};
