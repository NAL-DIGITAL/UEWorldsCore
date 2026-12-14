// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UWGiftItem.generated.h"

class UUWAffinityComponent;

/**
 * UWGiftItem — DataAsset describing an item that can be given to NPCs.
 *
 * Stored separately from UUWItem because gifts have NPC-specific reaction
 * tables ("Jane loves roses, Bob hates them"). The actual inventory item
 * is referenced by ItemID; the cooking/inventory layer resolves the asset.
 */
UCLASS(BlueprintType, Blueprintable)
class UWSOCIAL_API UUWGiftItem : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Item identifier matching FUWItemStack / UUWItem. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Gift|Identity")
	FName ItemID;

	/** Player-facing display name (overrides the inventory item's name if set). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Gift|Identity")
	FText DisplayName;

	/**
	 * Per-NPC affinity delta for giving this gift.
	 * Key = NPC identifier (matches AUWNPCBase::NPCID or actor tag).
	 * Value = signed affinity change ("Jane" -> +10, "Bob" -> -5).
	 * If an NPC is not listed, falls back to DefaultAffinityDelta.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Gift|Reactions")
	TMap<FName, int32> NPCAffinityModifiers;

	/** Fallback affinity delta for any NPC not present in NPCAffinityModifiers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Gift|Reactions")
	int32 DefaultAffinityDelta = 1;

	/** Prompt shown when the player initiates a gift action. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Gift|Dialogue")
	FText GivePromptText;

	/** Line the NPC says when accepting / liking the gift. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Gift|Dialogue")
	FText AcceptResponse;

	/** Line the NPC says when refusing / disliking the gift. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Gift|Dialogue")
	FText RejectResponse;

	/** Get the affinity delta this gift would produce for the named NPC. */
	UFUNCTION(BlueprintPure, Category = "UW Gift")
	int32 GetAffinityDeltaFor(FName NPCID) const;

	/**
	 * Apply this gift to the supplied AffinityComponent on behalf of Player.
	 * Resolves the delta from NPCAffinityModifiers and records history.
	 * @return true if any affinity change was applied.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Gift")
	bool ApplyTo(UUWAffinityComponent* Component, AActor* Player, FName NPCID) const;

	/**
	 * Give this gift from Player to NPC.
	 *
	 * Finds the NPC's affinity component, creating one if the NPC has none, and
	 * uses that component's own NPCID for the reaction lookup — so a caller does
	 * not have to know either the component or the id. This is the entry point
	 * gameplay should use; ApplyTo stays for callers that already hold both.
	 *
	 * @return true if an affinity change was applied.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Gift")
	bool GiveTo(AActor* NPC, AActor* Player) const;
};
