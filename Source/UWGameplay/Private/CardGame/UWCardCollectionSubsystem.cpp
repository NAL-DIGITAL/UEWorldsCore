// Copyright NALWorlds Team. All Rights Reserved.

#include "CardGame/UWCardCollectionSubsystem.h"
#include "Inventory/UWLootTable.h"
#include "Inventory/UWItem.h"

void UUWCardCollectionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UUWCardCollectionSubsystem::Deinitialize()
{
	OwnedCards.Empty();
	DeckLoadouts.Empty();
	Super::Deinitialize();
}

// ========== IUWModuleSaveable ==========

void UUWCardCollectionSubsystem::WriteSaveData(FMemoryWriter& Ar)
{
	int32 Version = 1;
	Ar << Version;
	Ar << OwnedCards;

	int32 LoadoutCount = DeckLoadouts.Num();
	Ar << LoadoutCount;
	for (auto& Pair : DeckLoadouts)
	{
		FName Key = Pair.Key;
		Ar << Key;
		Ar << Pair.Value.LoadoutName;
		Ar << Pair.Value.CardIDs;
	}
}

void UUWCardCollectionSubsystem::ReadSaveData(FMemoryReader& Ar)
{
	int32 Version = 0;
	Ar << Version;
	if (Version < 1) { return; }

	Ar << OwnedCards;

	int32 LoadoutCount = 0;
	Ar << LoadoutCount;
	DeckLoadouts.Empty(LoadoutCount);
	for (int32 i = 0; i < LoadoutCount; ++i)
	{
		FName Key = NAME_None;
		FUWCardDeckLoadout Loadout;
		Ar << Key;
		Ar << Loadout.LoadoutName;
		Ar << Loadout.CardIDs;
		DeckLoadouts.Add(Key, MoveTemp(Loadout));
	}
}

// ========== Collection ==========

void UUWCardCollectionSubsystem::GrantCard(FName CardID, int32 Count)
{
	if (CardID.IsNone() || Count <= 0) { return; }

	int32& Existing = OwnedCards.FindOrAdd(CardID);
	Existing += Count;
	OnCardCollectionChanged.Broadcast(CardID, Existing);
}

bool UUWCardCollectionSubsystem::RevokeCard(FName CardID, int32 Count)
{
	if (CardID.IsNone() || Count <= 0) { return false; }

	int32* Existing = OwnedCards.Find(CardID);
	if (!Existing || *Existing < Count) { return false; }

	*Existing -= Count;
	const int32 NewCount = *Existing;
	if (NewCount == 0)
	{
		OwnedCards.Remove(CardID);
	}
	OnCardCollectionChanged.Broadcast(CardID, NewCount);
	return true;
}

bool UUWCardCollectionSubsystem::HasCard(FName CardID, int32 RequiredCount) const
{
	const int32* Existing = OwnedCards.Find(CardID);
	return Existing && *Existing >= RequiredCount;
}

int32 UUWCardCollectionSubsystem::GetCardCount(FName CardID) const
{
	const int32* Existing = OwnedCards.Find(CardID);
	return Existing ? *Existing : 0;
}

// ========== Loadouts ==========

void UUWCardCollectionSubsystem::SaveDeckLoadout(FName LoadoutName, const TArray<FName>& CardIDs)
{
	if (LoadoutName.IsNone()) { return; }

	FUWCardDeckLoadout Loadout;
	Loadout.LoadoutName = LoadoutName;
	Loadout.CardIDs = CardIDs;
	DeckLoadouts.Add(LoadoutName, MoveTemp(Loadout));
}

TArray<FName> UUWCardCollectionSubsystem::LoadDeckLoadout(FName LoadoutName) const
{
	if (const FUWCardDeckLoadout* Found = DeckLoadouts.Find(LoadoutName))
	{
		return Found->CardIDs;
	}
	return TArray<FName>();
}

void UUWCardCollectionSubsystem::DeleteDeckLoadout(FName LoadoutName)
{
	DeckLoadouts.Remove(LoadoutName);
}

TArray<FName> UUWCardCollectionSubsystem::GetLoadoutNames() const
{
	TArray<FName> Out;
	DeckLoadouts.GenerateKeyArray(Out);
	return Out;
}

// ========== Boosters ==========

TArray<FName> UUWCardCollectionSubsystem::OpenBoosterPack(UUWLootTable* Table)
{
	TArray<FName> Granted;
	if (!Table) { return Granted; }

	// UWLootTable returns UWInventory item stacks. We treat the item's FName as the
	// CardID for now; project glue can replace this with a richer mapping.
	const TArray<FUWItemStack> Rolled = Table->GenerateLoot(0, 1.0f);
	for (const FUWItemStack& Stack : Rolled)
	{
		if (!Stack.Item) { continue; }
		const FName CardID = Stack.Item->GetFName();
		const int32 Count = FMath::Max(1, Stack.Count);
		GrantCard(CardID, Count);
		Granted.Add(CardID);
	}
	return Granted;
}
