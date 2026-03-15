// Copyright NALWorlds Team. All Rights Reserved.

#include "Network/UWMatchFlowSubsystem.h"
#include "TimerManager.h"

void UUWMatchFlowSubsystem::SetMatchConfig(UUWMatchFlowConfig* Config)
{
	if (!Config)
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWMatchFlowSubsystem::SetMatchConfig - Null config."));
		return;
	}
	ActiveConfig = Config;
	UE_LOG(LogTemp, Log, TEXT("UUWMatchFlowSubsystem: Match config set (WarmupDuration=%.1f, RoundDuration=%.1f, MaxRounds=%d)."),
		Config->WarmupDuration, Config->RoundDuration, Config->MaxRounds);
}

bool UUWMatchFlowSubsystem::TransitionTo(EUWMatchPhase NewPhase)
{
	if (!ValidateTransition(CurrentPhase, NewPhase))
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWMatchFlowSubsystem::TransitionTo - Invalid transition from %d to %d."),
			static_cast<int32>(CurrentPhase), static_cast<int32>(NewPhase));
		return false;
	}

	const EUWMatchPhase OldPhase = CurrentPhase;
	CurrentPhase = NewPhase;

	ClearPhaseTimer();

	// Handle phase-specific logic
	switch (NewPhase)
	{
	case EUWMatchPhase::Warmup:
		if (ActiveConfig)
		{
			StartPhaseTimer(ActiveConfig->WarmupDuration);
		}
		break;

	case EUWMatchPhase::InProgress:
		// Increment round if coming from Lobby/Warmup or from RoundEnd (next round)
		if (OldPhase == EUWMatchPhase::Warmup || OldPhase == EUWMatchPhase::Lobby)
		{
			CurrentRound = 1;
		}
		else if (OldPhase == EUWMatchPhase::RoundEnd)
		{
			CurrentRound++;
		}

		if (ActiveConfig && ActiveConfig->RoundDuration > 0.0f)
		{
			StartPhaseTimer(ActiveConfig->RoundDuration);
		}
		break;

	case EUWMatchPhase::RoundEnd:
		// Brief pause between rounds - use a fixed 5 second delay
		StartPhaseTimer(5.0f);
		break;

	case EUWMatchPhase::PostMatch:
		if (ActiveConfig)
		{
			StartPhaseTimer(ActiveConfig->PostMatchDuration);
		}
		break;

	case EUWMatchPhase::Lobby:
		CurrentRound = 0;
		break;
	}

	UE_LOG(LogTemp, Log, TEXT("UUWMatchFlowSubsystem: Phase transition %d -> %d (Round %d)."),
		static_cast<int32>(OldPhase), static_cast<int32>(NewPhase), CurrentRound);

	OnPhaseChanged.Broadcast(OldPhase, NewPhase);
	return true;
}

float UUWMatchFlowSubsystem::GetPhaseTimeRemaining() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0f;
	}

	const FTimerManager& TimerManager = World->GetTimerManager();
	if (!TimerManager.IsTimerActive(PhaseTimerHandle))
	{
		return 0.0f;
	}

	return TimerManager.GetTimerRemaining(PhaseTimerHandle);
}

void UUWMatchFlowSubsystem::OnPhaseTimerExpired()
{
	switch (CurrentPhase)
	{
	case EUWMatchPhase::Warmup:
		TransitionTo(EUWMatchPhase::InProgress);
		break;

	case EUWMatchPhase::InProgress:
		TransitionTo(EUWMatchPhase::RoundEnd);
		break;

	case EUWMatchPhase::RoundEnd:
		// Check if we should go to another round or post-match
		if (ActiveConfig && CurrentRound < ActiveConfig->MaxRounds)
		{
			TransitionTo(EUWMatchPhase::InProgress);
		}
		else
		{
			TransitionTo(EUWMatchPhase::PostMatch);
		}
		break;

	case EUWMatchPhase::PostMatch:
		TransitionTo(EUWMatchPhase::Lobby);
		break;

	default:
		break;
	}
}

bool UUWMatchFlowSubsystem::ValidateTransition(EUWMatchPhase From, EUWMatchPhase To) const
{
	switch (From)
	{
	case EUWMatchPhase::Lobby:
		return To == EUWMatchPhase::Warmup || To == EUWMatchPhase::InProgress;

	case EUWMatchPhase::Warmup:
		return To == EUWMatchPhase::InProgress;

	case EUWMatchPhase::InProgress:
		return To == EUWMatchPhase::RoundEnd;

	case EUWMatchPhase::RoundEnd:
		return To == EUWMatchPhase::InProgress || To == EUWMatchPhase::PostMatch;

	case EUWMatchPhase::PostMatch:
		return To == EUWMatchPhase::Lobby;

	default:
		return false;
	}
}

void UUWMatchFlowSubsystem::StartPhaseTimer(float Duration)
{
	UWorld* World = GetWorld();
	if (!World || Duration <= 0.0f)
	{
		return;
	}

	World->GetTimerManager().SetTimer(
		PhaseTimerHandle,
		this,
		&UUWMatchFlowSubsystem::OnPhaseTimerExpired,
		Duration,
		false);
}

void UUWMatchFlowSubsystem::ClearPhaseTimer()
{
	UWorld* World = GetWorld();
	if (World)
	{
		World->GetTimerManager().ClearTimer(PhaseTimerHandle);
	}
}
