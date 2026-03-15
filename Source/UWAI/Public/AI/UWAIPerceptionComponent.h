// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AI/UWAITypes.h"
#include "UWAIPerceptionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWAIActorPerceivedDelegate, AActor*, PerceivedActor, const FUWAIStimulus&, Stimulus);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWAIActorForgottenDelegate, AActor*, ForgottenActor);

/**
 * UWAIPerceptionComponent - Lightweight perception system for UW NPCs.
 *
 * Receives stimuli from UWAISubsystem::BroadcastStimulus, maintains a list of
 * perceived actors with per-sense tracking, and auto-forgets actors after a
 * configurable timeout. Designed to feed behavior tree blackboards via the
 * BTService_UWUpdatePerception service.
 *
 * Simpler than UE's AIPerception — tag-driven, no sense configs, integrates
 * directly with the UW signal/stimulus pipeline.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWAI_API UUWAIPerceptionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWAIPerceptionComponent();

	/** How long after last stimulus before an actor is forgotten (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Perception", meta = (ClampMin = "0.1"))
	float ForgetTime = 5.0f;

	/** Minimum stimulus strength required to perceive an actor (0..1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Perception", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PerceptionThreshold = 0.1f;

	/** If set, only process stimuli matching these tags */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Perception")
	FGameplayTagContainer AcceptedStimulusTypes;

	/** Called when a new actor enters perception (or re-enters after being forgotten) */
	UPROPERTY(BlueprintAssignable, Category = "UW|AI|Perception")
	FUWAIActorPerceivedDelegate OnActorPerceived;

	/** Called when a previously perceived actor is forgotten */
	UPROPERTY(BlueprintAssignable, Category = "UW|AI|Perception")
	FUWAIActorForgottenDelegate OnActorForgotten;

	/**
	 * Process an incoming stimulus. Called by UWAISubsystem during broadcast.
	 * Filters by AcceptedStimulusTypes and PerceptionThreshold before updating state.
	 */
	void ReceiveStimulus(const FUWAIStimulus& Stimulus);

	/** Get all currently perceived actors */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI|Perception")
	TArray<FUWAIPerceivedActor> GetPerceivedActors() const;

	/** Check if a specific actor is currently perceived */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI|Perception")
	bool IsActorPerceived(AActor* Actor) const;

	/** Get the perceived data for a specific actor (returns false if not perceived) */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI|Perception")
	bool GetPerceivedActorData(AActor* Actor, FUWAIPerceivedActor& OutData) const;

	/** Get the nearest perceived actor matching optional tag filter */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI|Perception")
	AActor* GetNearestPerceivedActor(FGameplayTag SenseFilter) const;

	/** Force-forget an actor (e.g. on death or teleport) */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Perception")
	void ForgetActor(AActor* Actor);

	/** Clear all perceived actors */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Perception")
	void ClearPerception();

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Map from actor to their perceived data */
	TMap<TWeakObjectPtr<AActor>, FUWAIPerceivedActor> PerceivedActors;

	/** Remove expired perceived actors based on ForgetTime */
	void CleanupExpiredPerceptions();
};
