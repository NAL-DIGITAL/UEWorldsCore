// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Save/IUWModuleSaveable.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWCardCollectionSubsystem.generated.h"

class UUWLootTable;

/**
 * Saved deck loadout (named bundle of CardIDs).
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWCardDeckLoadout
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Card|Loadout")
	FName LoadoutName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Card|Loadout")
	TArray<FName> CardIDs;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnCardCollectionChanged, FName, CardID, int32, NewCount);

/**
 * UWCardCollectionSubsystem - Per-player persistent card collection.
 * Stores owned cards (with duplicate counts) and named deck loadouts.
 *
 * Persists via IUWModuleSaveable so the central UWSaveSubsystem pipeline
 * picks it up automatically.
 */
UCLASS()
class UWGAMEPLAY_API UUWCardCollectionSubsystem : public UGameInstanceSubsystem, public IUWModuleSaveable
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// IUWModuleSaveable
	virtual FName GetSaveKey() const override { return FName("CardCollection"); }
	virtual void WriteSaveData(FMemoryWriter& Ar) override;
	virtual void ReadSaveData(FMemoryReader& Ar) override;

	// ========== Collection ==========

	/** Add Count copies of the given card to the player's collection. */
	UFUNCTION(BlueprintCallable, Category = "UW Card|Collection")
	void GrantCard(FName CardID, int32 Count = 1);

	/** Remove Count copies. Returns true if the player had enough to remove. */
	UFUNCTION(BlueprintCallable, Category = "UW Card|Collection")
	bool RevokeCard(FName CardID, int32 Count = 1);

	/** Returns true if the player owns at least RequiredCount copies of the card. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Card|Collection")
	bool HasCard(FName CardID, int32 RequiredCount = 1) const;

	/** Get the owned count of the specified card (0 if not owned). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Card|Collection")
	int32 GetCardCount(FName CardID) const;

	/** Get a snapshot of all owned cards as CardID -> count. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Card|Collection")
	TMap<FName, int32> GetAllOwnedCards() const { return OwnedCards; }

	// ========== Loadouts ==========

	/** Save (or overwrite) a named deck loadout. */
	UFUNCTION(BlueprintCallable, Category = "UW Card|Loadout")
	void SaveDeckLoadout(FName LoadoutName, const TArray<FName>& CardIDs);

	/** Returns the CardID list for the named loadout (empty if not found). */
	UFUNCTION(BlueprintCallable, Category = "UW Card|Loadout")
	TArray<FName> LoadDeckLoadout(FName LoadoutName) const;

	/** Delete a named loadout. */
	UFUNCTION(BlueprintCallable, Category = "UW Card|Loadout")
	void DeleteDeckLoadout(FName LoadoutName);

	/** Get all saved loadout names. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Card|Loadout")
	TArray<FName> GetLoadoutNames() const;

	// ========== Booster Packs ==========

	/**
	 * Open a booster pack defined by a UWLootTable.
	 *
	 * NOTE: UWLootTable currently rolls UUWItem entries (UWInventory). Mapping items
	 * to CardIDs is left to project glue (e.g. an ItemID -> CardID mapping data asset).
	 * This implementation grants any returned items whose name matches a known CardID 1:1
	 * and logs a warning for anything else. Replace once a card-specific loot table is added.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Card|Boosters")
	TArray<FName> OpenBoosterPack(UUWLootTable* Table);

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW Card|Events")
	FUWOnCardCollectionChanged OnCardCollectionChanged;

protected:
	/** CardID -> owned count. */
	UPROPERTY()
	TMap<FName, int32> OwnedCards;

	UPROPERTY()
	TMap<FName, FUWCardDeckLoadout> DeckLoadouts;
};
