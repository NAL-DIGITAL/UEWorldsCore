// Copyright NALWorlds Team. All Rights Reserved.

#include "CardGame/UWCardEncounterSubsystem.h"
#include "CardGame/UWCardGameplayTags.h"
#include "CardGame/UWDeckComponent.h"
#include "Core/UWGameplayMessageSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "TurnBased/UWTurnManagerSubsystem.h"

void UUWCardEncounterSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UUWCardEncounterSubsystem::Deinitialize()
{
	bEncounterActive = false;
	ParticipantsList.Reset();
	CurrentParticipant.Reset();
	TurnManager.Reset();
	Super::Deinitialize();
}

void UUWCardEncounterSubsystem::StartEncounter(const TArray<AActor*>& Participants)
{
	UWorld* World = GetWorld();
	if (!World) { return; }

	// Card encounters are server-authoritative. Only run on authority.
	const ENetMode NetMode = World->GetNetMode();
	if (NetMode == NM_Client)
	{
		return;
	}

	ParticipantsList.Reset();
	for (AActor* P : Participants)
	{
		if (P)
		{
			ParticipantsList.Add(P);

			// Initialize each participant's deck.
			if (UUWDeckComponent* Deck = P->FindComponentByClass<UUWDeckComponent>())
			{
				Deck->StartingHandSize = StartingHandSize;
				Deck->InitializeDeck();
				Deck->DrawCard(StartingHandSize);
				Deck->RefillMana();
			}
		}
	}

	if (ParticipantsList.Num() == 0)
	{
		return;
	}

	// Cache the turn manager for ordering hooks (currently advisory — phase logic is local).
	TurnManager = World->GetSubsystem<UUWTurnManagerSubsystem>();

	bEncounterActive = true;
	TurnNumber = 1;
	CurrentParticipantIndex = 0;

	BeginParticipantTurn(CurrentParticipantIndex);
}

void UUWCardEncounterSubsystem::BeginParticipantTurn(int32 ParticipantIndex)
{
	if (!ParticipantsList.IsValidIndex(ParticipantIndex)) { return; }

	CurrentParticipantIndex = ParticipantIndex;
	CurrentParticipant = ParticipantsList[ParticipantIndex];

	if (AActor* Active = CurrentParticipant.Get())
	{
		OnTurnStarted.Broadcast(Active);
	}

	SetPhase(EUWCardTurnPhase::Untap);
}

void UUWCardEncounterSubsystem::AdvancePhase()
{
	if (!bEncounterActive) { return; }

	switch (TurnPhase)
	{
	case EUWCardTurnPhase::None:    SetPhase(EUWCardTurnPhase::Untap);  break;
	case EUWCardTurnPhase::Untap:   SetPhase(EUWCardTurnPhase::Upkeep); break;
	case EUWCardTurnPhase::Upkeep:  SetPhase(EUWCardTurnPhase::Draw);   break;
	case EUWCardTurnPhase::Draw:    SetPhase(EUWCardTurnPhase::Main1);  break;
	case EUWCardTurnPhase::Main1:   SetPhase(EUWCardTurnPhase::Combat); break;
	case EUWCardTurnPhase::Combat:  SetPhase(EUWCardTurnPhase::Main2);  break;
	case EUWCardTurnPhase::Main2:   SetPhase(EUWCardTurnPhase::End);    break;
	case EUWCardTurnPhase::End:
	{
		// Wrap around: hand off to next participant.
		const int32 NextIdx = (CurrentParticipantIndex + 1) % ParticipantsList.Num();
		if (NextIdx == 0)
		{
			++TurnNumber;
		}
		BeginParticipantTurn(NextIdx);
		break;
	}
	default: break;
	}
}

void UUWCardEncounterSubsystem::EndTurn(AActor* Participant)
{
	UWorld* World = GetWorld();
	if (!World) { return; }

	if (World->GetNetMode() == NM_Client)
	{
		ServerEndTurn(Participant);
		return;
	}

	if (!CurrentParticipant.IsValid() || CurrentParticipant.Get() != Participant)
	{
		return;
	}

	// Skip directly to End -> AdvancePhase wraps to next player.
	SetPhase(EUWCardTurnPhase::End);
	AdvancePhase();
}

void UUWCardEncounterSubsystem::ServerEndTurn_Implementation(AActor* Participant)
{
	EndTurn(Participant);
}

void UUWCardEncounterSubsystem::SetPhase(EUWCardTurnPhase NewPhase)
{
	if (TurnPhase == NewPhase) { return; }
	TurnPhase = NewPhase;

	OnEnterPhase(NewPhase);
	OnPhaseChanged.Broadcast(NewPhase);

	// Broadcast on the gameplay message bus.
	UWorld* World = GetWorld();
	if (!World) { return; }
	UGameInstance* GI = World->GetGameInstance();
	if (!GI) { return; }
	UUWGameplayMessageSubsystem* Msg = GI->GetSubsystem<UUWGameplayMessageSubsystem>();
	if (!Msg) { return; }

	FGameplayTag PhaseTag;
	switch (NewPhase)
	{
	case EUWCardTurnPhase::Untap:  PhaseTag = UWTags::Card_Phase_Untap.GetTag();  break;
	case EUWCardTurnPhase::Upkeep: PhaseTag = UWTags::Card_Phase_Upkeep.GetTag(); break;
	case EUWCardTurnPhase::Draw:   PhaseTag = UWTags::Card_Phase_Draw.GetTag();   break;
	case EUWCardTurnPhase::Main1:
	case EUWCardTurnPhase::Main2:  PhaseTag = UWTags::Card_Phase_Main.GetTag();   break;
	case EUWCardTurnPhase::Combat: PhaseTag = UWTags::Card_Phase_Combat.GetTag(); break;
	case EUWCardTurnPhase::End:    PhaseTag = UWTags::Card_Phase_End.GetTag();    break;
	default: return;
	}

	FUWGameplayMessage Payload;
	Payload.Channel = PhaseTag;
	Payload.Source = CurrentParticipant.Get();
	Payload.IntValue = TurnNumber;
	Msg->BroadcastMessage(PhaseTag, Payload);
}

void UUWCardEncounterSubsystem::OnEnterPhase(EUWCardTurnPhase NewPhase)
{
	AActor* Active = CurrentParticipant.Get();
	if (!Active) { return; }

	UUWDeckComponent* Deck = Active->FindComponentByClass<UUWDeckComponent>();
	if (!Deck) { return; }

	switch (NewPhase)
	{
	case EUWCardTurnPhase::Untap:
		// Reset per-turn flags. Currently no tap/untap state on cards; placeholder for ext.
		break;
	case EUWCardTurnPhase::Upkeep:
		// Refill mana at the start of a turn.
		Deck->RefillMana();
		break;
	case EUWCardTurnPhase::Draw:
		Deck->DrawCard(CardsDrawnPerTurn);
		break;
	default: break;
	}
}
