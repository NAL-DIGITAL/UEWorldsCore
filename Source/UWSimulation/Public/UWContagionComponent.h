// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWContagionComponent — per-actor side of the contagion engine.
// Holds the list of currently-carried payloads (diseases, rumors, fire, etc.).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWSimulationTypes.h"
#include "UWContagionComponent.generated.h"

/**
 * Runtime record of a single payload currently carried by an actor.
 */
USTRUCT(BlueprintType)
struct UWSIMULATION_API FUWCarriedPayload
{
	GENERATED_BODY()

	/** Payload type — UW.Contagion.Disease.Influenza, UW.Contagion.Fire, ... */
	UPROPERTY(BlueprintReadOnly, Category = "Contagion")
	FGameplayTag PayloadTag;

	/** Granular content within the payload (rumour body, strain id, etc.). */
	UPROPERTY(BlueprintReadOnly, Category = "Contagion")
	FGameplayTag ContentTag;

	/** Current strength (0..1+). Decays by FUWContagionDef::DecayPerHour. */
	UPROPERTY(BlueprintReadOnly, Category = "Contagion")
	float Strength = 1.f;
};

/**
 * Component that holds the actor's currently-carried contagion payloads
 * and participates in propagation via UUWContagionSubsystem.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWSIMULATION_API UUWContagionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWContagionComponent();

	/** Apply or refresh a payload on this actor. */
	UFUNCTION(BlueprintCallable, Category = "Contagion")
	void Infect(FGameplayTag PayloadTag, FGameplayTag ContentTag, float Strength);

	/** Remove a payload entirely (cure). */
	UFUNCTION(BlueprintCallable, Category = "Contagion")
	void Cure(FGameplayTag PayloadTag);

	/** True if this actor is currently carrying a payload of the given tag. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Contagion")
	bool IsCarrying(FGameplayTag PayloadTag) const;

	/** All payloads currently held. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Contagion")
	const TArray<FUWCarriedPayload>& GetCarriedPayloads() const { return Payloads; }

	/** Apply per-tick decay. Called by the subsystem. */
	void ApplyDecay(float Hours);

	/** Direct mutable access for the subsystem propagation step. */
	TArray<FUWCarriedPayload>& GetMutablePayloads() { return Payloads; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY()
	TArray<FUWCarriedPayload> Payloads;
};
