// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UWCardEncounterSubsystem.generated.h"

class UUWTurnManagerSubsystem;

UENUM(BlueprintType)
enum class EUWCardTurnPhase : uint8
{
	None,
	Untap,
	Upkeep,
	Draw,
	Main1,
	Combat,
	Main2,
	End
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnCardEncounterPhaseChanged, EUWCardTurnPhase, NewPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnCardEncounterTurnStarted, AActor*, Participant);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnCardEncounterEnded, AActor*, Winner);

/**
 * UWCardEncounterSubsystem - Per-world subsystem orchestrating MTG-style turn flow
 * (Untap -> Upkeep -> Draw -> Main1 -> Combat -> Main2 -> End -> next participant).
 *
 * Delegates participant ordering to UUWTurnManagerSubsystem and broadcasts phase
 * changes via UWGameplayMessageSubsystem (UW.Card.Phase.* tags) so UI / AI / scripts
 * can react without direct coupling.
 */
UCLASS()
class UWGAMEPLAY_API UUWCardEncounterSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ========== Encounter API ==========

	/** Begin a card encounter. Initializes each participant's UWDeckComponent and draws starting hands.
	 *  Server only — must be called from authority. */
	UFUNCTION(BlueprintCallable, Category = "UW Card|Encounter")
	void StartEncounter(const TArray<AActor*>& Participants);

	/** Advance the active turn through phases (Untap -> ... -> End -> next participant Untap). */
	UFUNCTION(BlueprintCallable, Category = "UW Card|Encounter")
	void AdvancePhase();

	/** End the current participant's turn (validates Participant matches CurrentParticipant). */
	UFUNCTION(BlueprintCallable, Category = "UW Card|Encounter")
	void EndTurn(AActor* Participant);

	/** Server RPC entry point if a client wants to declare end of turn. */
	UFUNCTION(Server, Reliable)
	void ServerEndTurn(AActor* Participant);

	// ========== Queries ==========

	UFUNCTION(BlueprintPure, Category = "UW Card|Encounter")
	AActor* GetCurrentParticipant() const { return CurrentParticipant.Get(); }

	UFUNCTION(BlueprintPure, Category = "UW Card|Encounter")
	EUWCardTurnPhase GetTurnPhase() const { return TurnPhase; }

	UFUNCTION(BlueprintPure, Category = "UW Card|Encounter")
	int32 GetTurnNumber() const { return TurnNumber; }

	UFUNCTION(BlueprintPure, Category = "UW Card|Encounter")
	bool IsEncounterActive() const { return bEncounterActive; }

	// ========== Configuration ==========

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Card|Configuration", meta = (ClampMin = "0"))
	int32 StartingHandSize = 5;

	/** Number of cards drawn each Draw phase. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Card|Configuration", meta = (ClampMin = "0"))
	int32 CardsDrawnPerTurn = 1;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW Card|Encounter|Events")
	FUWOnCardEncounterPhaseChanged OnPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW Card|Encounter|Events")
	FUWOnCardEncounterTurnStarted OnTurnStarted;

	UPROPERTY(BlueprintAssignable, Category = "UW Card|Encounter|Events")
	FUWOnCardEncounterEnded OnEncounterEnded;

protected:
	UPROPERTY()
	TWeakObjectPtr<AActor> CurrentParticipant;

	UPROPERTY()
	EUWCardTurnPhase TurnPhase = EUWCardTurnPhase::None;

	UPROPERTY()
	int32 TurnNumber = 0;

	UPROPERTY()
	TWeakObjectPtr<UUWTurnManagerSubsystem> TurnManager;

	/** Server-tracked participant list (in turn order). */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> ParticipantsList;

	UPROPERTY()
	int32 CurrentParticipantIndex = 0;

	UPROPERTY()
	bool bEncounterActive = false;

	/** Set the phase, fire events, broadcast on UWGameplayMessageSubsystem. */
	void SetPhase(EUWCardTurnPhase NewPhase);

	/** Run the side effects associated with entering NewPhase (draw cards, refill mana, etc.). */
	void OnEnterPhase(EUWCardTurnPhase NewPhase);

	/** Move to the next participant and start their turn at Untap. */
	void BeginParticipantTurn(int32 ParticipantIndex);
};
