// Copyright NALWorlds Team. All Rights Reserved.

#include "CardGame/UWDeckComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "CardGame/UWCardData.h"
#include "CardGame/UWCardGameplayTags.h"
#include "Core/UWGameplayMessageSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

UUWDeckComponent::UUWDeckComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWDeckComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UUWDeckComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// Owner-only: opponents see only the counts, not the contents.
	DOREPLIFETIME_CONDITION(UUWDeckComponent, DeckPile, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UUWDeckComponent, HandPile, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UUWDeckComponent, GravePile, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UUWDeckComponent, ExilePile, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UUWDeckComponent, CurrentMana, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UUWDeckComponent, MaxMana, COND_OwnerOnly);

	// Public counts.
	DOREPLIFETIME(UUWDeckComponent, HandCount);
	DOREPLIFETIME(UUWDeckComponent, DeckCount);
	DOREPLIFETIME(UUWDeckComponent, GraveCount);
}

UAbilitySystemComponent* UUWDeckComponent::GetOwnerASC() const
{
	if (AActor* Owner = GetOwner())
	{
		if (IAbilitySystemInterface* AsASCInterface = Cast<IAbilitySystemInterface>(Owner))
		{
			return AsASCInterface->GetAbilitySystemComponent();
		}
		// Fallback to component lookup.
		return Owner->FindComponentByClass<UAbilitySystemComponent>();
	}
	return nullptr;
}

void UUWDeckComponent::SyncCounts()
{
	HandCount = HandPile.Num();
	DeckCount = DeckPile.Num();
	GraveCount = GravePile.Num();
}

void UUWDeckComponent::InitializeDeck()
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority()) { return; }

	DeckPile = StartingDeck;
	HandPile.Reset();
	GravePile.Reset();
	ExilePile.Reset();

	ShuffleDeck();
	SyncCounts();
}

void UUWDeckComponent::ShuffleDeck()
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority()) { return; }

	const int32 N = DeckPile.Num();
	for (int32 i = N - 1; i > 0; --i)
	{
		const int32 j = FMath::RandRange(0, i);
		if (i != j)
		{
			DeckPile.Swap(i, j);
		}
	}
	OnDeckShuffled.Broadcast();
}

void UUWDeckComponent::DrawCard(int32 Count)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || Count <= 0) { return; }

	for (int32 i = 0; i < Count; ++i)
	{
		if (DeckPile.Num() == 0)
		{
			// Auto-recycle grave when deck empty (configurable later via flag).
			if (GravePile.Num() == 0) { break; }
			ShuffleGraveIntoDeck();
		}

		// Pop from end (top of deck).
		const TSoftObjectPtr<UUWCardData> Drawn = DeckPile.Last();
		DeckPile.RemoveAt(DeckPile.Num() - 1, 1, EAllowShrinking::No);
		HandPile.Add(Drawn);

		if (UUWCardData* CardData = Drawn.LoadSynchronous())
		{
			OnCardDrawn.Broadcast(CardData);
		}
	}

	SyncCounts();
}

void UUWDeckComponent::Mulligan(const TArray<int32>& Indices)
{
	AActor* Owner = GetOwner();
	if (!Owner) { return; }

	if (!Owner->HasAuthority())
	{
		ServerMulligan(Indices);
		return;
	}

	if (Indices.Num() == 0) { return; }

	// Remove highest index first to keep lower indices valid.
	TArray<int32> Sorted = Indices;
	Sorted.Sort([](const int32& A, const int32& B) { return A > B; });

	int32 Returned = 0;
	for (int32 Idx : Sorted)
	{
		if (HandPile.IsValidIndex(Idx))
		{
			DeckPile.Add(HandPile[Idx]);
			HandPile.RemoveAt(Idx);
			++Returned;
		}
	}

	if (Returned > 0)
	{
		ShuffleDeck();
		DrawCard(Returned);
	}

	SyncCounts();
}

void UUWDeckComponent::ServerMulligan_Implementation(const TArray<int32>& Indices)
{
	Mulligan(Indices);
}

void UUWDeckComponent::DiscardCard(int32 HandIndex)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority()) { return; }
	if (!HandPile.IsValidIndex(HandIndex)) { return; }

	GravePile.Add(HandPile[HandIndex]);
	HandPile.RemoveAt(HandIndex);
	SyncCounts();
}

void UUWDeckComponent::ExileCard(int32 HandIndex)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority()) { return; }
	if (!HandPile.IsValidIndex(HandIndex)) { return; }

	ExilePile.Add(HandPile[HandIndex]);
	HandPile.RemoveAt(HandIndex);
	SyncCounts();
}

void UUWDeckComponent::ShuffleGraveIntoDeck()
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority()) { return; }

	DeckPile.Append(GravePile);
	GravePile.Reset();
	ShuffleDeck();
	SyncCounts();
}

void UUWDeckComponent::RefillMana()
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority()) { return; }
	CurrentMana = MaxMana;
}

void UUWDeckComponent::SetMaxMana(int32 NewMax)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority()) { return; }
	MaxMana = FMath::Max(0, NewMax);
}

bool UUWDeckComponent::PlayCard(int32 HandIndex, AActor* Target)
{
	AActor* Owner = GetOwner();
	if (!Owner) { return false; }

	if (!Owner->HasAuthority())
	{
		ServerPlayCard(HandIndex, Target);
		// Optimistic; server result not yet known. Return true if local validation passes.
		return HandPile.IsValidIndex(HandIndex);
	}

	return PlayCardServer(HandIndex, Target);
}

void UUWDeckComponent::ServerPlayCard_Implementation(int32 HandIndex, AActor* Target)
{
	PlayCardServer(HandIndex, Target);
}

bool UUWDeckComponent::PlayCardServer(int32 HandIndex, AActor* Target)
{
	if (!HandPile.IsValidIndex(HandIndex))
	{
		return false;
	}

	UUWCardData* Card = HandPile[HandIndex].LoadSynchronous();
	if (!Card)
	{
		return false;
	}

	// Validate mana.
	if (Card->ManaCost > CurrentMana)
	{
		return false;
	}

	// Validate target presence according to TargetingMode.
	const bool bRequiresTarget =
		Card->TargetingMode == EUWCardTargetingMode::EnemyUnit ||
		Card->TargetingMode == EUWCardTargetingMode::FriendlyUnit ||
		Card->TargetingMode == EUWCardTargetingMode::Tile ||
		Card->TargetingMode == EUWCardTargetingMode::EnemyHand;
	if (bRequiresTarget && !IsValid(Target))
	{
		return false;
	}

	// Activate ability via owner's ASC.
	if (Card->EffectAbility)
	{
		if (UAbilitySystemComponent* ASC = GetOwnerASC())
		{
			// Best-effort: TryActivateAbilityByClass. Subclassers can override
			// for richer activation (target data, ability-specific payloads).
			ASC->TryActivateAbilityByClass(Card->EffectAbility, true);
		}
	}

	// Pay cost.
	CurrentMana -= Card->ManaCost;

	// Move from hand to grave.
	GravePile.Add(HandPile[HandIndex]);
	HandPile.RemoveAt(HandIndex);
	SyncCounts();

	OnCardPlayed.Broadcast(Card, Target);

	// Broadcast a global gameplay message so other systems (UI, AI, encounter sub) can react.
	if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
	{
		if (UUWGameplayMessageSubsystem* Msg = GI->GetSubsystem<UUWGameplayMessageSubsystem>())
		{
			FUWGameplayMessage MsgPayload;
			MsgPayload.Channel = UWTags::Card_Event_Played.GetTag();
			MsgPayload.Source = GetOwner();
			MsgPayload.Target = Target;
			MsgPayload.IntValue = Card->ManaCost;
			Msg->BroadcastMessage(UWTags::Card_Event_Played.GetTag(), MsgPayload);
		}
	}

	return true;
}
