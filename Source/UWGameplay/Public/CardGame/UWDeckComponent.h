// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWDeckComponent.generated.h"

class UUWCardData;
class UAbilitySystemComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnCardDrawn, UUWCardData*, Card);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnCardPlayed, UUWCardData*, Card, AActor*, Target);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWOnDeckShuffled);

/**
 * UWDeckComponent - Replicated deck/hand/grave/exile manager.
 *
 * Replication strategy:
 *   - The four pile arrays are owner-only (only the controlling client sees them).
 *   - HandCount / DeckCount / GraveCount are visible to all clients so opponents
 *     can render "X cards in hand" without leaking content.
 *   - Server is authoritative for all draws / plays / shuffles.
 *
 * Server RPCs (ServerPlayCard / ServerMulligan) are the entry points clients call;
 * the convenience BlueprintCallable methods auto-route via HasAuthority checks.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWDeckComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWDeckComponent();

	// ========== Replicated piles (owner-only) ==========

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW Deck|Piles")
	TArray<TSoftObjectPtr<UUWCardData>> DeckPile;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW Deck|Piles")
	TArray<TSoftObjectPtr<UUWCardData>> HandPile;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW Deck|Piles")
	TArray<TSoftObjectPtr<UUWCardData>> GravePile;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW Deck|Piles")
	TArray<TSoftObjectPtr<UUWCardData>> ExilePile;

	// ========== Public (count-only) replicated state ==========

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW Deck|Counts")
	int32 HandCount = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW Deck|Counts")
	int32 DeckCount = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW Deck|Counts")
	int32 GraveCount = 0;

	// ========== Configuration ==========

	/** Initial deck contents loaded into DeckPile by InitializeDeck. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Deck|Configuration")
	TArray<TSoftObjectPtr<UUWCardData>> StartingDeck;

	/** Cards drawn at the start of an encounter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Deck|Configuration", meta = (ClampMin = "0"))
	int32 StartingHandSize = 5;

	// ========== API (server-authoritative) ==========

	/** Load StartingDeck into DeckPile and shuffle. Server only. */
	UFUNCTION(BlueprintCallable, Category = "UW Deck")
	void InitializeDeck();

	/** Pop Count cards from DeckPile, push into HandPile. Server only. */
	UFUNCTION(BlueprintCallable, Category = "UW Deck")
	void DrawCard(int32 Count = 1);

	/** Return the cards at the given hand indices to the deck, shuffle, draw same count. Server only. */
	UFUNCTION(BlueprintCallable, Category = "UW Deck")
	void Mulligan(const TArray<int32>& Indices);

	/** Move the card at HandIndex to GravePile. Server only. */
	UFUNCTION(BlueprintCallable, Category = "UW Deck")
	void DiscardCard(int32 HandIndex);

	/** Move the card at HandIndex to ExilePile. Server only. */
	UFUNCTION(BlueprintCallable, Category = "UW Deck")
	void ExileCard(int32 HandIndex);

	/** Move every card from GravePile back into DeckPile and shuffle. Server only. */
	UFUNCTION(BlueprintCallable, Category = "UW Deck")
	void ShuffleGraveIntoDeck();

	/** Shuffle DeckPile in place. Server only. */
	UFUNCTION(BlueprintCallable, Category = "UW Deck")
	void ShuffleDeck();

	/** Activate the EffectAbility of the card at HandIndex on Target.
	 *  Routes through ServerPlayCard if called on a client.
	 *  Validates mana, target, and Activates the ability via the owner's ASC. */
	UFUNCTION(BlueprintCallable, Category = "UW Deck")
	bool PlayCard(int32 HandIndex, AActor* Target);

	// ========== Mana ==========

	/** Current mana available this turn. Replicated owner-only. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW Deck|Mana")
	int32 CurrentMana = 0;

	/** Max mana (refilled at start of turn). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW Deck|Mana")
	int32 MaxMana = 10;

	UFUNCTION(BlueprintCallable, Category = "UW Deck|Mana")
	void RefillMana();

	UFUNCTION(BlueprintCallable, Category = "UW Deck|Mana")
	void SetMaxMana(int32 NewMax);

	// ========== Server RPCs ==========

	UFUNCTION(Server, Reliable)
	void ServerPlayCard(int32 HandIndex, AActor* Target);

	UFUNCTION(Server, Reliable)
	void ServerMulligan(const TArray<int32>& Indices);

	// ========== Delegates ==========

	UPROPERTY(BlueprintAssignable, Category = "UW Deck|Events")
	FUWOnCardDrawn OnCardDrawn;

	UPROPERTY(BlueprintAssignable, Category = "UW Deck|Events")
	FUWOnCardPlayed OnCardPlayed;

	UPROPERTY(BlueprintAssignable, Category = "UW Deck|Events")
	FUWOnDeckShuffled OnDeckShuffled;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Resolve the owning actor's AbilitySystemComponent. */
	UAbilitySystemComponent* GetOwnerASC() const;

	/** Sync HandCount/DeckCount/GraveCount with their pile sizes. Server only. */
	void SyncCounts();

	/** Internal play logic, runs only on server. */
	bool PlayCardServer(int32 HandIndex, AActor* Target);
};
