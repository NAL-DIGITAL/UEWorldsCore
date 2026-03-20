// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWSmartLocation.h"
#include "AI/UWAmbientRuleSet.h"
#include "AI/UWSmartLocationSubsystem.h"
#include "TimerManager.h"

AUWSmartLocation::AUWSmartLocation()
{
	PrimaryActorTick.bCanEverTick = false; // We use timer-based evaluation, not tick
}

// =============================================================================
// Lifecycle
// =============================================================================

void AUWSmartLocation::BeginPlay()
{
	Super::BeginPlay();

	if (UWorld* World = GetWorld())
	{
		if (UUWSmartLocationSubsystem* Subsystem = World->GetSubsystem<UUWSmartLocationSubsystem>())
		{
			Subsystem->RegisterLocation(this);
		}
	}
}

void AUWSmartLocation::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bScriptActive)
	{
		DeactivateScript();
	}

	if (UWorld* World = GetWorld())
	{
		if (UUWSmartLocationSubsystem* Subsystem = World->GetSubsystem<UUWSmartLocationSubsystem>())
		{
			Subsystem->UnregisterLocation(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}

// =============================================================================
// Signal System Integration
// =============================================================================

void AUWSmartLocation::ReceiveSignal(AUWPrimitive* Sender, FName SignalName,
	const FUWSignalPayload& Payload)
{
	static const FName ActivateName(TEXT("Activate"));
	static const FName DeactivateName(TEXT("Deactivate"));

	if (SignalName == ActivateName)
	{
		ActivateScript();
	}
	else if (SignalName == DeactivateName)
	{
		DeactivateScript();
	}
	else
	{
		Super::ReceiveSignal(Sender, SignalName, Payload);
	}
}

// =============================================================================
// Script Activation / Deactivation
// =============================================================================

void AUWSmartLocation::ActivateScript()
{
	if (bScriptActive)
	{
		return;
	}

	if (!RuleSet)
	{
		UE_LOG(LogTemp, Warning, TEXT("AUWSmartLocation [%s]: Cannot activate — no RuleSet assigned."),
			*GetName());
		return;
	}

	// Clear and seed the tuple space with initial tuples from the rule set
	TupleSpace.Clear();
	for (const FUWTuple& InitTuple : RuleSet->InitialTuples)
	{
		TupleSpace.Add(InitTuple);
	}

	bScriptActive = true;

	// Start periodic rule evaluation via timer
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			RuleEvalTimerHandle,
			this,
			&AUWSmartLocation::EvaluateRules,
			TickInterval,
			/*bLoop=*/ true
		);
	}

	OnSceneStarted.Broadcast(this);
}

void AUWSmartLocation::DeactivateScript()
{
	if (!bScriptActive)
	{
		return;
	}

	// Stop the evaluation timer
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RuleEvalTimerHandle);
	}

	// Clear all participants (broadcast leave for each)
	TArray<TWeakObjectPtr<AActor>> ParticipantKeys;
	Participants.GetKeys(ParticipantKeys);
	for (const TWeakObjectPtr<AActor>& WeakNPC : ParticipantKeys)
	{
		if (AActor* NPC = WeakNPC.Get())
		{
			OnParticipantLeft.Broadcast(this, NPC);
		}
	}
	Participants.Empty();

	// Clear the tuple space
	TupleSpace.Clear();

	bScriptActive = false;

	OnSceneEnded.Broadcast(this);
}

// =============================================================================
// Participant Management
// =============================================================================

bool AUWSmartLocation::AddParticipant(AActor* NPC, FGameplayTag RoleTag)
{
	if (!NPC)
	{
		return false;
	}

	if (!bScriptActive)
	{
		return false;
	}

	if (Participants.Num() >= MaxParticipants)
	{
		return false;
	}

	// Check if NPC is already a participant
	TWeakObjectPtr<AActor> WeakNPC(NPC);
	if (Participants.Contains(WeakNPC))
	{
		return false;
	}

	// Check role capacity from the RuleSet
	if (RuleSet)
	{
		for (const FUWAmbientRole& AmbientRole : RuleSet->Roles)
		{
			if (AmbientRole.RoleTag == RoleTag)
			{
				if (CountRole(RoleTag) >= AmbientRole.MaxCount)
				{
					return false;
				}
				break;
			}
		}
	}

	// Create participant state
	FUWParticipantState State;
	State.RoleTag = RoleTag;
	State.CurrentState = NAME_None;
	State.bActionInProgress = false;
	State.CurrentActionTag = FGameplayTag();
	State.ActiveRuleIndex = -1;

	Participants.Add(WeakNPC, State);

	OnParticipantJoined.Broadcast(this, NPC);

	return true;
}

void AUWSmartLocation::RemoveParticipant(AActor* NPC)
{
	if (!NPC)
	{
		return;
	}

	TWeakObjectPtr<AActor> WeakNPC(NPC);
	if (Participants.Remove(WeakNPC) > 0)
	{
		OnParticipantLeft.Broadcast(this, NPC);
	}
}

// =============================================================================
// Action Completion
// =============================================================================

void AUWSmartLocation::NotifyActionComplete(AActor* NPC, bool bSuccess)
{
	if (!NPC)
	{
		return;
	}

	TWeakObjectPtr<AActor> WeakNPC(NPC);
	FUWParticipantState* State = Participants.Find(WeakNPC);
	if (!State)
	{
		return;
	}

	if (bSuccess && RuleSet && State->ActiveRuleIndex >= 0
		&& State->ActiveRuleIndex < RuleSet->Rules.Num())
	{
		const FUWAmbientRule& Rule = RuleSet->Rules[State->ActiveRuleIndex];

		// Apply deferred add tuples
		for (const FUWTuple& Tuple : Rule.DeferredAddTuples)
		{
			TupleSpace.Add(Tuple);
		}

		// Apply deferred remove tuples
		for (const FUWTuple& Tuple : Rule.DeferredRemoveTuples)
		{
			TupleSpace.Remove(Tuple);
		}

		// Transition to next state
		if (Rule.NextState != NAME_None)
		{
			State->CurrentState = Rule.NextState;
		}

		// Check if this rule terminates the actor's participation
		if (Rule.bTerminatesActor)
		{
			State->bActionInProgress = false;
			RemoveParticipant(NPC);
			return;
		}
	}

	State->bActionInProgress = false;
	State->CurrentActionTag = FGameplayTag();
	State->ActiveRuleIndex = -1;
}

// =============================================================================
// Rule Evaluation (Timer Callback)
// =============================================================================

void AUWSmartLocation::EvaluateRules()
{
	CleanupParticipants();

	if (!bScriptActive || !RuleSet)
	{
		return;
	}

	for (auto& Pair : Participants)
	{
		FUWParticipantState& State = Pair.Value;

		// Skip participants that are already performing an action
		if (State.bActionInProgress)
		{
			continue;
		}

		// Find a matching rule for this participant's role and state
		const FUWAmbientRule* MatchedRule = RuleSet->FindMatchingRule(
			State.RoleTag,
			State.CurrentState,
			TupleSpace
		);

		if (!MatchedRule)
		{
			continue;
		}

		// Determine the rule index for deferred effects
		const int32 RuleIndex = static_cast<int32>(MatchedRule - RuleSet->Rules.GetData());

		// Apply immediate effects: add tuples
		for (const FUWTuple& Tuple : MatchedRule->AddTuples)
		{
			TupleSpace.Add(Tuple);
		}

		// Apply immediate effects: remove tuples
		for (const FUWTuple& Tuple : MatchedRule->RemoveTuples)
		{
			TupleSpace.Remove(Tuple);
		}

		// Mark participant as having an action in progress
		State.bActionInProgress = true;
		State.CurrentActionTag = MatchedRule->ActionTag;
		State.ActiveRuleIndex = RuleIndex;
	}

	// Check if minimum role counts are still met
	if (!AreMinimumRolesMet())
	{
		DeactivateScript();
	}
}

void AUWSmartLocation::CleanupParticipants()
{
	TArray<TWeakObjectPtr<AActor>> ToRemove;

	for (auto& Pair : Participants)
	{
		if (!Pair.Key.IsValid())
		{
			ToRemove.Add(Pair.Key);
		}
	}

	for (const TWeakObjectPtr<AActor>& WeakNPC : ToRemove)
	{
		Participants.Remove(WeakNPC);
		// Cannot broadcast OnParticipantLeft for destroyed actors (pointer is invalid)
	}
}

bool AUWSmartLocation::AreMinimumRolesMet() const
{
	if (!RuleSet)
	{
		return true;
	}

	for (const FUWAmbientRole& AmbientRole : RuleSet->Roles)
	{
		if (AmbientRole.MinCount > 0 && CountRole(AmbientRole.RoleTag) < AmbientRole.MinCount)
		{
			return false;
		}
	}

	return true;
}

int32 AUWSmartLocation::CountRole(const FGameplayTag& RoleTag) const
{
	int32 Count = 0;
	for (const auto& Pair : Participants)
	{
		if (Pair.Value.RoleTag == RoleTag)
		{
			++Count;
		}
	}
	return Count;
}
