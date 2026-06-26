// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWProcessComponent — per-actor side of the value-over-time engine.
// Owns a list of active processes (rot/rust/heal/grow/...) whose values
// are driven each tick by UUWProcessRuleSubsystem.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWSimulationTypes.h"
#include "UWProcessComponent.generated.h"

/**
 * Runtime state for a single active process on an actor.
 * Stored inline in UUWProcessComponent::ActiveProcesses.
 */
USTRUCT(BlueprintType)
struct UWSIMULATION_API FUWActiveProcess
{
	GENERATED_BODY()

	/** Process identity (e.g., UW.Process.Rot). */
	UPROPERTY(BlueprintReadOnly, Category = "Process")
	FGameplayTag ProcessTag;

	/** Current accumulated value (rot percent, healing percent, etc.). */
	UPROPERTY(BlueprintReadOnly, Category = "Process")
	float CurrentValue = 0.f;

	/** Real-world hours of integration so far (debug / inspection). */
	UPROPERTY(BlueprintReadOnly, Category = "Process")
	float AccumulatedHours = 0.f;

	/** True once the value crossed TransitionThreshold and the transition fired. */
	UPROPERTY(BlueprintReadOnly, Category = "Process")
	bool bTransitioned = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnProcessTransition, FGameplayTag, ProcessTag);

/**
 * Attaches to an actor to participate in the value-over-time simulation.
 * Add a process via StartProcess(); the world subsystem ticks it automatically.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWSIMULATION_API UUWProcessComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWProcessComponent();

	/** Processes to auto-start in BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Process")
	TArray<FGameplayTag> InitialProcesses;

	/** Begin (or reset) a process on this owner. */
	UFUNCTION(BlueprintCallable, Category = "Process")
	void StartProcess(FGameplayTag ProcessTag, float InitialValue = 0.f);

	/** Stop a running process. */
	UFUNCTION(BlueprintCallable, Category = "Process")
	void StopProcess(FGameplayTag ProcessTag);

	/** Read current value of a process (0 if not active). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Process")
	float GetProcessValue(FGameplayTag ProcessTag) const;

	/** Called by the subsystem with the per-tick delta. */
	void ApplyDelta(FGameplayTag ProcessTag, float Delta, float HoursDelta);

	/** Mark a process as transitioned (called by subsystem on threshold crossing). */
	void MarkTransitioned(FGameplayTag ProcessTag);

	/** All active processes (for inspection / save). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Process")
	const TArray<FUWActiveProcess>& GetActiveProcesses() const { return ActiveProcesses; }

	/** Internal find helper — returns nullptr if not present. */
	FUWActiveProcess* FindActiveProcess(FGameplayTag ProcessTag);

	/** Broadcast when a process crosses its TransitionThreshold. */
	UPROPERTY(BlueprintAssignable, Category = "Process")
	FUWOnProcessTransition OnProcessTransition;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Live process records. */
	UPROPERTY()
	TArray<FUWActiveProcess> ActiveProcesses;
};
