// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWMOBASubsystem.generated.h"

class AUWLanePath;
class AUWWardVolume;
class AUWMinion;
class AActor;

/**
 * Static description of a MOBA item shop entry.  Items are instant-buy: there
 * is no auction or escrow.  Components reference other item IDs that the
 * buying logic auto-consumes if available (component-merge upgrades).
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWMOBAItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Item")
	FName ItemID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Item")
	FText Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Item", meta = (ClampMin = "0"))
	int64 Cost = 100;

	/** UWEconomySubsystem currency key. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Item")
	FName CurrencyID;

	/** Other ItemIDs that this item subsumes; consumed at purchase if owned. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Item")
	TArray<FName> Components;

	/** Tags applied as buffs to the buyer's pawn on purchase. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Item")
	FGameplayTagContainer Effects;
};

/**
 * UWMOBASubsystem — Per-world coordinator for MOBA matches.
 *
 * Tracks lanes, wards, nexus health, item shop, and jungle camp buff state.
 * Hosts AI Director helpers (push / farm / retreat) by querying
 * UWInfluenceMapSubsystem (resolved by class lookup) and the kung-fu
 * attack-slot manager (UWAttackManagerSubsystem).
 *
 * WorldSubsystem (not GameInstance) because MOBA matches are per-world.
 */
UCLASS()
class UWGAMEPLAY_API UUWMOBASubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ========== Registration ==========

	/** Lanes auto-register on BeginPlay; subsystem picks them up via this call. */
	UFUNCTION(BlueprintCallable, Category = "UW MOBA")
	void RegisterLane(AUWLanePath* Lane);

	/** Wards auto-register; subsystem schedules cleanup as part of registration. */
	UFUNCTION(BlueprintCallable, Category = "UW MOBA")
	void RegisterWard(AUWWardVolume* Ward);

	// ========== Visibility ==========

	/**
	 * Union of every active ward owned by TeamID with the natural vision radii
	 * of every champion on that team.  Used by client-side fog-of-war culling
	 * and AI threat assessment.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW MOBA|Vision")
	TArray<AActor*> GetVisibleActorsForTeam(int32 TeamID) const;

	// ========== Match Flow ==========

	/** Start lane spawning, jungle camp respawns, and the match clock. */
	UFUNCTION(BlueprintCallable, Category = "UW MOBA|Match")
	void StartMatch();

	/** Stop spawning and broadcast match end. */
	UFUNCTION(BlueprintCallable, Category = "UW MOBA|Match")
	void EndMatch(int32 WinningTeamID);

	// ========== Shop ==========

	/**
	 * Server-authoritative item purchase.  Deducts CurrencyID from Buyer's
	 * UWEconomySubsystem balance and applies item Effects via gameplay tags.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW MOBA|Shop")
	bool PurchaseItem(AActor* Buyer, FName ItemID);

	// ========== State ==========

	/** Nexus HP per team.  Replicated reads come from the GameState — this
	 *  subsystem only mirrors them server-side for AI queries. */
	UPROPERTY(BlueprintReadOnly, Category = "UW MOBA|State")
	TMap<int32, int32> NexusHealth;

	/** Active item shop listings.  Designer-edited or pulled from a data table. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Shop")
	TArray<FUWMOBAItem> ItemShop;

	/** Per-actor list of active jungle / shop buff IDs, keyed by buffed actor.
	 *  Not exposed to Blueprint because UHT does not support TMap with TWeakObjectPtr keys. */
	TMap<TWeakObjectPtr<AActor>, FGameplayTagContainer> ActiveBuffs;

protected:
	UPROPERTY()
	TArray<TWeakObjectPtr<AUWLanePath>> LanePaths;

	UPROPERTY()
	TArray<TWeakObjectPtr<AUWWardVolume>> ActiveWards;

	/** Find an item descriptor by ID.  Returns nullptr if missing. */
	const FUWMOBAItem* FindItem(FName ItemID) const;

	/** Apply purchase: deduct currency, consume components, register buffs. */
	bool ApplyPurchase(AActor* Buyer, const FUWMOBAItem& Item);
};
