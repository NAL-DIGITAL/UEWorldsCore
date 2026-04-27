// Copyright NALWorlds Team. All Rights Reserved.

#include "TurnBased/UWTurnManagerSubsystem.h"
#include "UWGameplay.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

DECLARE_STATS_GROUP(TEXT("UWTurnBased"), STATGROUP_UWTurnBased, STATCAT_Advanced);
DECLARE_CYCLE_STAT(TEXT("UWTurnManager Tick"), STAT_UWTurnManagerTick, STATGROUP_UWTurnBased);

// ========== Subsystem Overrides ==========

TStatId UUWTurnManagerSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWTurnManagerSubsystem, STATGROUP_UWTurnBased);
}

void UUWTurnManagerSubsystem::Tick(float DeltaTime)
{
	SCOPE_CYCLE_COUNTER(STAT_UWTurnManagerTick);

	if (!bGameActive)
	{
		return;
	}

	// Turn timer countdown
	if (TurnTimeLimit > 0.f && TurnTimeRemaining > 0.f)
	{
		TurnTimeRemaining -= DeltaTime;
		if (TurnTimeRemaining <= 0.f)
		{
			TurnTimeRemaining = 0.f;
			UE_LOG(LogUWGameplay, Log, TEXT("UWTurnManager: Turn timer expired for participant '%s', auto-ending turn."),
				*Participants[CurrentTurnIndex].ParticipantID.ToString());
			EndTurn();
		}
	}
}

// ========== Game Flow ==========

void UUWTurnManagerSubsystem::StartGame(const TArray<FUWTurnParticipant>& Players)
{
	if (Players.Num() == 0)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWTurnManager: Cannot start game with 0 participants."));
		return;
	}

	Participants = Players;
	SortParticipants();

	CurrentRound = 0;
	CurrentTurnIndex = 0;
	ActionQueue.Empty();
	bGameActive = true;

	UE_LOG(LogUWGameplay, Log, TEXT("UWTurnManager: Game started with %d participants."), Participants.Num());

	BeginNewRound();
}

void UUWTurnManagerSubsystem::EndTurn()
{
	if (!bGameActive || Participants.Num() == 0)
	{
		return;
	}

	// Fire end-of-turn delegate
	OnTurnEnded.Broadcast(Participants[CurrentTurnIndex]);

	UE_LOG(LogUWGameplay, Log, TEXT("UWTurnManager: Turn ended for '%s' (Round %d)."),
		*Participants[CurrentTurnIndex].ParticipantID.ToString(), CurrentRound);

	// Advance to next participant, or start new round
	if (!AdvanceToNextParticipant())
	{
		// All participants have had their turn this round
		OnRoundCompleted.Broadcast(CurrentRound);

		UE_LOG(LogUWGameplay, Log, TEXT("UWTurnManager: Round %d completed."), CurrentRound);

		// Check if only one (or zero) participants remain
		if (GetAliveParticipantCount() <= 1)
		{
			UE_LOG(LogUWGameplay, Log, TEXT("UWTurnManager: Game over — %d participant(s) remaining."), GetAliveParticipantCount());
			bGameActive = false;
			SetPhase(EUWTurnPhase::None);
			return;
		}

		BeginNewRound();
	}
	else
	{
		BeginCurrentTurn();
	}
}

void UUWTurnManagerSubsystem::AdvancePhase()
{
	if (!bGameActive)
	{
		return;
	}

	const EUWTurnPhase NextPhase = GetNextPhase(CurrentPhase);

	if (NextPhase == EUWTurnPhase::None)
	{
		// Phase sequence exhausted — end the turn
		EndTurn();
		return;
	}

	SetPhase(NextPhase);
}

void UUWTurnManagerSubsystem::SkipTurn()
{
	if (!bGameActive || Participants.Num() == 0)
	{
		return;
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWTurnManager: Participant '%s' skipped their turn."),
		*Participants[CurrentTurnIndex].ParticipantID.ToString());

	EndTurn();
}

// ========== Actions ==========

bool UUWTurnManagerSubsystem::SubmitAction(const FUWActionRequest& Action)
{
	if (!bGameActive)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWTurnManager: Cannot submit action — no game active."));
		return false;
	}

	if (CurrentPhase != EUWTurnPhase::Main && CurrentPhase != EUWTurnPhase::Combat)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWTurnManager: Cannot submit action during phase %d."),
			static_cast<int32>(CurrentPhase));
		return false;
	}

	ActionQueue.Add(Action);
	OnActionSubmitted.Broadcast(Action);

	UE_LOG(LogUWGameplay, Verbose, TEXT("UWTurnManager: Action '%s' submitted by '%s' → '%s'."),
		*Action.ActionType.ToString(), *Action.SourceID.ToString(), *Action.TargetID.ToString());

	return true;
}

void UUWTurnManagerSubsystem::ResolveActions()
{
	if (!bGameActive)
	{
		return;
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWTurnManager: Resolving %d queued actions."), ActionQueue.Num());

	for (const FUWActionRequest& Action : ActionQueue)
	{
		// Default resolution: all actions succeed.
		// Override OnActionResolved in Blueprint or bind a delegate for custom validation.
		const bool bSuccess = true;
		OnActionResolved.Broadcast(Action, bSuccess);
	}

	ActionQueue.Empty();
}

void UUWTurnManagerSubsystem::UseAction()
{
	if (!bGameActive || Participants.Num() == 0)
	{
		return;
	}

	FUWTurnParticipant& Current = Participants[CurrentTurnIndex];
	if (Current.ActionsRemaining > 0)
	{
		Current.ActionsRemaining--;

		UE_LOG(LogUWGameplay, Verbose, TEXT("UWTurnManager: '%s' used an action, %d remaining."),
			*Current.ParticipantID.ToString(), Current.ActionsRemaining);

		if (Current.ActionsRemaining <= 0)
		{
			EndTurn();
		}
	}
}

// ========== Participants ==========

void UUWTurnManagerSubsystem::EliminateParticipant(FName ParticipantID)
{
	FUWTurnParticipant* Participant = FindParticipant(ParticipantID);
	if (!Participant)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWTurnManager: Cannot eliminate unknown participant '%s'."),
			*ParticipantID.ToString());
		return;
	}

	if (Participant->bEliminated)
	{
		return; // Already eliminated
	}

	Participant->bEliminated = true;
	OnParticipantEliminated.Broadcast(*Participant);

	UE_LOG(LogUWGameplay, Log, TEXT("UWTurnManager: Participant '%s' eliminated. %d remaining."),
		*ParticipantID.ToString(), GetAliveParticipantCount());

	// If the eliminated participant is the current player, end their turn
	if (bGameActive && CurrentTurnIndex < Participants.Num()
		&& Participants[CurrentTurnIndex].ParticipantID == ParticipantID)
	{
		EndTurn();
	}

	// Check for game over
	if (bGameActive && GetAliveParticipantCount() <= 1)
	{
		UE_LOG(LogUWGameplay, Log, TEXT("UWTurnManager: Game over — %d participant(s) remaining after elimination."),
			GetAliveParticipantCount());
		bGameActive = false;
		SetPhase(EUWTurnPhase::None);
	}
}

bool UUWTurnManagerSubsystem::GetCurrentParticipant(FUWTurnParticipant& OutParticipant) const
{
	if (!bGameActive || Participants.Num() == 0 || CurrentTurnIndex >= Participants.Num())
	{
		return false;
	}

	OutParticipant = Participants[CurrentTurnIndex];
	return true;
}

TArray<FUWTurnParticipant> UUWTurnManagerSubsystem::GetParticipantsInOrder() const
{
	TArray<FUWTurnParticipant> Sorted = Participants;
	Sorted.Sort([](const FUWTurnParticipant& A, const FUWTurnParticipant& B)
	{
		return A.TurnOrder < B.TurnOrder;
	});
	return Sorted;
}

void UUWTurnManagerSubsystem::SetTurnOrder(const TArray<FName>& OrderedIDs)
{
	for (int32 i = 0; i < OrderedIDs.Num(); ++i)
	{
		FUWTurnParticipant* Participant = FindParticipant(OrderedIDs[i]);
		if (Participant)
		{
			Participant->TurnOrder = i;
		}
	}
	SortParticipants();

	UE_LOG(LogUWGameplay, Log, TEXT("UWTurnManager: Turn order manually set for %d participants."), OrderedIDs.Num());
}

void UUWTurnManagerSubsystem::ShuffleTurnOrder()
{
	const int32 Num = Participants.Num();
	if (Num <= 1)
	{
		return;
	}

	// Fisher-Yates shuffle of turn order values
	TArray<int32> Orders;
	Orders.Reserve(Num);
	for (int32 i = 0; i < Num; ++i)
	{
		Orders.Add(i);
	}

	for (int32 i = Num - 1; i > 0; --i)
	{
		const int32 j = FMath::RandRange(0, i);
		Orders.Swap(i, j);
	}

	for (int32 i = 0; i < Num; ++i)
	{
		Participants[i].TurnOrder = Orders[i];
	}

	SortParticipants();

	UE_LOG(LogUWGameplay, Log, TEXT("UWTurnManager: Turn order shuffled."));
}

bool UUWTurnManagerSubsystem::IsMyTurn(APlayerController* PC) const
{
	if (!bGameActive || !PC || Participants.Num() == 0 || CurrentTurnIndex >= Participants.Num())
	{
		return false;
	}

	return Participants[CurrentTurnIndex].Player.Get() == PC;
}

int32 UUWTurnManagerSubsystem::GetAliveParticipantCount() const
{
	int32 Count = 0;
	for (const FUWTurnParticipant& P : Participants)
	{
		if (!P.bEliminated)
		{
			++Count;
		}
	}
	return Count;
}

// ========== Private Implementation ==========

void UUWTurnManagerSubsystem::SortParticipants()
{
	Participants.Sort([](const FUWTurnParticipant& A, const FUWTurnParticipant& B)
	{
		return A.TurnOrder < B.TurnOrder;
	});
}

void UUWTurnManagerSubsystem::BeginCurrentTurn()
{
	if (CurrentTurnIndex >= Participants.Num())
	{
		return;
	}

	FUWTurnParticipant& Current = Participants[CurrentTurnIndex];

	// Handle skip-next-turn
	if (Current.bSkipNextTurn)
	{
		Current.bSkipNextTurn = false;
		UE_LOG(LogUWGameplay, Log, TEXT("UWTurnManager: Participant '%s' skipped (bSkipNextTurn)."),
			*Current.ParticipantID.ToString());
		EndTurn();
		return;
	}

	// Reset turn timer
	TurnTimeRemaining = TurnTimeLimit;

	// Reset actions for the new turn (default 1 unless externally configured)
	if (Current.ActionsRemaining <= 0)
	{
		Current.ActionsRemaining = 1;
	}

	// Start at PreTurn phase
	if (bAutoAdvancePhases)
	{
		SetPhase(EUWTurnPhase::PreTurn);
	}
	else
	{
		SetPhase(EUWTurnPhase::Main);
	}

	OnTurnStarted.Broadcast(Current, CurrentRound);

	UE_LOG(LogUWGameplay, Log, TEXT("UWTurnManager: Turn started for '%s' (Round %d, Phase %d)."),
		*Current.ParticipantID.ToString(), CurrentRound, static_cast<int32>(CurrentPhase));
}

bool UUWTurnManagerSubsystem::AdvanceToNextParticipant()
{
	const int32 Num = Participants.Num();
	if (Num == 0)
	{
		return false;
	}

	// Circular walk: step forward exactly Num times. If we land back on the
	// starting index without finding a non-eliminated participant, the round
	// is complete. The previous version used `<= StartIndex` which fired
	// incorrectly on N=2 the first time it stepped (e.g. 0 → 1, 1 <= 0 is
	// false, but 1 → 0 was reported as "round complete" without checking 0).
	const int32 StartIndex = CurrentTurnIndex;
	for (int32 i = 0; i < Num; ++i)
	{
		CurrentTurnIndex = (CurrentTurnIndex + 1) % Num;

		if (CurrentTurnIndex == StartIndex)
		{
			// We've come back around — round is complete.
			return false;
		}

		if (!Participants[CurrentTurnIndex].bEliminated)
		{
			return true;
		}
	}

	return false; // No eligible participants found.
}

void UUWTurnManagerSubsystem::BeginNewRound()
{
	++CurrentRound;
	CurrentTurnIndex = 0;

	// Find the first non-eliminated participant
	for (int32 i = 0; i < Participants.Num(); ++i)
	{
		if (!Participants[i].bEliminated)
		{
			CurrentTurnIndex = i;
			break;
		}
	}

	// Reset per-round state for all participants
	for (FUWTurnParticipant& P : Participants)
	{
		if (!P.bEliminated)
		{
			P.ActionsRemaining = FMath::Max(P.ActionsRemaining, 1);
		}
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWTurnManager: Round %d started."), CurrentRound);

	BeginCurrentTurn();
}

void UUWTurnManagerSubsystem::SetPhase(EUWTurnPhase NewPhase)
{
	if (NewPhase == CurrentPhase)
	{
		return;
	}

	CurrentPhase = NewPhase;
	OnPhaseChanged.Broadcast(NewPhase);

	UE_LOG(LogUWGameplay, Verbose, TEXT("UWTurnManager: Phase changed to %d."), static_cast<int32>(NewPhase));
}

EUWTurnPhase UUWTurnManagerSubsystem::GetNextPhase(EUWTurnPhase Phase)
{
	switch (Phase)
	{
	case EUWTurnPhase::PreTurn:     return EUWTurnPhase::Main;
	case EUWTurnPhase::Main:        return EUWTurnPhase::Combat;
	case EUWTurnPhase::Combat:      return EUWTurnPhase::PostTurn;
	case EUWTurnPhase::PostTurn:    return EUWTurnPhase::None; // Turn is over
	case EUWTurnPhase::Intermission:return EUWTurnPhase::None; // Intermission is terminal
	default:                        return EUWTurnPhase::None;
	}
}

FUWTurnParticipant* UUWTurnManagerSubsystem::FindParticipant(FName ParticipantID)
{
	for (FUWTurnParticipant& P : Participants)
	{
		if (P.ParticipantID == ParticipantID)
		{
			return &P;
		}
	}
	return nullptr;
}

const FUWTurnParticipant* UUWTurnManagerSubsystem::FindParticipant(FName ParticipantID) const
{
	for (const FUWTurnParticipant& P : Participants)
	{
		if (P.ParticipantID == ParticipantID)
		{
			return &P;
		}
	}
	return nullptr;
}
