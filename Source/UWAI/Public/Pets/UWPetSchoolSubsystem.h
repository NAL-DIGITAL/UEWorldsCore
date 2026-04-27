// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Save/IUWModuleSaveable.h"
#include "Pets/UWPetSpeciesData.h"
#include "Core/UWGameplayMessageSubsystem.h"
#include "UWPetSchoolSubsystem.generated.h"

class UUWPetSpeciesData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnPetAcquired, const FUWPetInstance&, Pet);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnPetEvolved, const FGuid&, PetID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnEggHatched, const FGuid&, EggID);

/**
 * UWPetSchoolSubsystem — Owner-side database of eggs and pets.
 *
 * Lives on the GameInstance so state survives map travel. Implements
 * IUWModuleSaveable so the central save subsystem persists pets across
 * sessions.
 *
 * Responsibilities:
 *   - Track in-progress eggs (FUWEggInstance) and stored pets (FUWPetInstance)
 *   - Resolve breeding compatibility and produce new eggs
 *   - Resolve evolution conditions and advance stages
 *   - Bridge to UWMarketplaceSubsystem when listing a pet for trade
 *   - Listen to UW.Pet.Action.Hatched bus messages from AUWPetEgg and promote
 *     the egg to a Baby pet on receipt.
 *
 * Species data is held lazily as TSoftObjectPtr — assets are loaded on demand
 * during evolution / hatch / breed checks.
 */
UCLASS()
class UWAI_API UUWPetSchoolSubsystem : public UGameInstanceSubsystem, public IUWModuleSaveable
{
	GENERATED_BODY()

public:
	// ========== Lifecycle ==========
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ========== IUWModuleSaveable ==========
	virtual FName GetSaveKey() const override { return FName("PetSchool"); }
	virtual void WriteSaveData(FMemoryWriter& Ar) override;
	virtual void ReadSaveData(FMemoryReader& Ar) override;

	// ========== Queries ==========

	/** Look up a stored pet by stable instance ID. Returns default if missing. */
	UFUNCTION(BlueprintPure, Category = "UW|Pets")
	FUWPetInstance GetPet(const FGuid& PetID) const;

	/** All pets owned by a given player. */
	UFUNCTION(BlueprintPure, Category = "UW|Pets")
	TArray<FUWPetInstance> GetPlayerPets(const FUniqueNetIdRepl& OwnerID) const;

	// ========== Pet operations ==========

	/**
	 * Attempt to breed two pets.  Both must be Adult+, owned (any owner — caller
	 * checks consent at UI/RPC layer), and listed in each other's
	 * UUWPetSpeciesData::BreedingPairs.
	 *
	 * @return  EggID guid on success.  Invalid guid on failure.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Pets")
	FGuid TryBreed(const FGuid& PetA, const FGuid& PetB);

	/**
	 * Attempt to evolve a pet to its next stage.  All EvolutionRequirements must
	 * be satisfied (tag, level, hours-alive).  Stage advances by one and stats
	 * are recomputed from BaseStatsByStage.
	 *
	 * @return true if evolution succeeded.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Pets")
	bool TryEvolve(const FGuid& PetID);

	/** Called by AUWPetEgg::BeginPlay (via the message bus or directly) to
	 *  register an in-progress egg with this subsystem. */
	UFUNCTION(BlueprintCallable, Category = "UW|Pets")
	void RegisterEgg(const FUWEggInstance& Egg);

	/**
	 * Called when an egg's hatch progress reaches 1.0.  Promotes the egg to a
	 * stage-1 (Baby) FUWPetInstance and broadcasts FUWOnPetAcquired.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Pets")
	void OnEggHatched(const FGuid& EggID);

	/**
	 * Bridge into UWMarketplaceSubsystem.  Wraps the pet in a marketplace
	 * listing addressed to the given counterparty.  No-op if marketplace
	 * subsystem is unavailable (e.g. headless dedicated test).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Pets|Trade")
	bool RegisterTradeOffer(const FGuid& PetID, const FUniqueNetIdRepl& Counterparty);

	// ========== Delegates ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|Pets|Events")
	FUWOnPetAcquired OnPetAcquired;

	UPROPERTY(BlueprintAssignable, Category = "UW|Pets|Events")
	FUWOnPetEvolved OnPetEvolved;

	UPROPERTY(BlueprintAssignable, Category = "UW|Pets|Events")
	FUWOnEggHatched OnEggHatchedDelegate;

protected:
	/** Active hatching eggs, keyed by EggID. Removed on hatch. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Pets")
	TMap<FGuid, FUWEggInstance> HatchingEggs;

	/** Stored pets, keyed by InstanceID. Survives across sessions via save. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Pets")
	TMap<FGuid, FUWPetInstance> StoredPets;

	/**
	 * Lazy-loaded species lookup table.  Populated by RegisterSpecies() / the
	 * Asset Manager scan.  Use ResolveSpecies() to load on demand.
	 */
	UPROPERTY()
	TMap<FName, TSoftObjectPtr<UUWPetSpeciesData>> SpeciesDatabase;

	/** Resolve a species pointer from SpeciesDatabase, doing a sync load if needed. */
	UUWPetSpeciesData* ResolveSpecies(FName SpeciesID) const;

	/** Bus listener for AUWPetEgg's Hatched broadcast — drives OnEggHatched. */
	UFUNCTION()
	void HandleEggHatchedMessage(FGameplayTag Channel, const FUWGameplayMessage& Message);

	FUWMessageListenerHandle HatchListenerHandle;
};
