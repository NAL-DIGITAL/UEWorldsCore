// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "AI/UWSmartLocationTypes.h"
#include "UWSmartLocation.generated.h"

class UUWAmbientRuleSet;

/**
 * AUWSmartLocation — FFXV-style ambient interaction point.
 *
 * A location (tavern, market stall, guard post) that runs a STRIPS-like
 * tuple-space script to orchestrate NPC behaviors. NPCs join as participants
 * with assigned roles, and rules are evaluated each tick to drive actions.
 *
 * Inherits AUWPrimitive for signal system integration — can be wired to
 * switches, timers, zones, etc. Responds to "Activate" / "Deactivate" signals.
 */
UCLASS(Blueprintable)
class UWAI_API AUWSmartLocation : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWSmartLocation();

	// ===== Configuration =====

	/** Props managed by this location (chairs, tables, counters). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	TArray<TSoftObjectPtr<AActor>> ManagedProps;

	/** How this location recruits NPCs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	EUWEmitterType EmitterType = EUWEmitterType::Script;

	/** Rules driving NPC behavior at this location. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	TObjectPtr<UUWAmbientRuleSet> RuleSet;

	/** Radius within which NPCs and players can activate this location. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation",
		meta = (ClampMin = 100.0))
	float ActivationRadius = 1000.f;

	/** Maximum number of participants at once. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation",
		meta = (ClampMin = 1))
	int32 MaxParticipants = 6;

	/** How often rules are evaluated (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation",
		meta = (ClampMin = 0.1))
	float TickInterval = 0.5f;

	// ===== Runtime State =====

	/** Is the script currently running? */
	UFUNCTION(BlueprintPure, Category = "UW|AI|SmartLocation")
	bool IsScriptActive() const { return bScriptActive; }

	/** Get current participant count. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|SmartLocation")
	int32 GetParticipantCount() const { return Participants.Num(); }

	// ===== Actions =====

	/** Start the ambient script. Seeds initial tuples from RuleSet. */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|SmartLocation")
	void ActivateScript();

	/** Stop the script. Clears all participants and tuple space. */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|SmartLocation")
	void DeactivateScript();

	/** Add an NPC as a participant with a role. Returns false if role full or NPC rejected. */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|SmartLocation")
	bool AddParticipant(AActor* NPC, FGameplayTag RoleTag);

	/** Remove an NPC from participation. */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|SmartLocation")
	void RemoveParticipant(AActor* NPC);

	/** Called when an NPC finishes its current action. Applies deferred effects. */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|SmartLocation")
	void NotifyActionComplete(AActor* NPC, bool bSuccess);

	/** Get the tuple space (read-only access for external queries). */
	const FUWTupleSpace& GetTupleSpace() const { return TupleSpace; }

	// ===== Delegates =====

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWSmartLocationEvent, AUWSmartLocation*, Location);
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSmartLocationParticipant, AUWSmartLocation*, Location, AActor*, NPC);

	UPROPERTY(BlueprintAssignable, Category = "UW|AI|SmartLocation")
	FUWSmartLocationEvent OnSceneStarted;

	UPROPERTY(BlueprintAssignable, Category = "UW|AI|SmartLocation")
	FUWSmartLocationEvent OnSceneEnded;

	UPROPERTY(BlueprintAssignable, Category = "UW|AI|SmartLocation")
	FUWSmartLocationParticipant OnParticipantJoined;

	UPROPERTY(BlueprintAssignable, Category = "UW|AI|SmartLocation")
	FUWSmartLocationParticipant OnParticipantLeft;

	/** Override: handle "Activate" and "Deactivate" signals. */
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName,
		const FUWSignalPayload& Payload) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Run one evaluation tick: evaluate rules for idle participants. */
	void EvaluateRules();

	/** Clean up destroyed/dead participants. */
	void CleanupParticipants();

	/** Check if minimum role counts are still met. */
	bool AreMinimumRolesMet() const;

	/** Count how many participants have a given role. */
	int32 CountRole(const FGameplayTag& RoleTag) const;

	FUWTupleSpace TupleSpace;
	TMap<TWeakObjectPtr<AActor>, FUWParticipantState> Participants;
	bool bScriptActive = false;
	float TimeSinceLastTick = 0.f;

	/** Timer handle for periodic rule evaluation. */
	FTimerHandle RuleEvalTimerHandle;
};
