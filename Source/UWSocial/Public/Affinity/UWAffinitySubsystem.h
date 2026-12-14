// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Save/IUWModuleSaveable.h"
#include "Affinity/UWAffinityTypes.h"
#include "UWAffinitySubsystem.generated.h"

class AActor;
class UUWAffinityComponent;

/**
 * UUWAffinitySubsystem — registry and persistence for NPC relationship meters.
 *
 * UWAffinityComponent was a complete implementation that nothing ever created,
 * nothing ever decayed and nothing ever saved (2026-09-08 audit, wave D3). This
 * subsystem is the missing half: it lets gameplay reach an NPC's meter without
 * knowing whether the NPC has one yet, and it carries the meters into and out
 * of the save file.
 *
 * A GameInstance subsystem rather than a world one, because UWSaveSubsystem
 * only collects IUWModuleSaveable from game-instance subsystems — and because a
 * relationship should outlive a level transition.
 *
 * Load ordering is handled explicitly: module save data is restored before the
 * world's NPCs necessarily exist, so restored rows for an absent NPC are held
 * and applied when that NPC registers. See UWLife/docs/DUPLICATES_AND_OWNERSHIP.md §5.
 */
UCLASS()
class UWSOCIAL_API UUWAffinitySubsystem : public UGameInstanceSubsystem, public IUWModuleSaveable
{
	GENERATED_BODY()

public:
	// ========== Access ==========

	/**
	 * The affinity component on NPC, creating and registering one if absent.
	 * Returns null only for an invalid actor.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Affinity")
	static UUWAffinityComponent* FindOrCreateFor(AActor* NPC);

	/** The affinity component on NPC, or null when the NPC has never had one. */
	UFUNCTION(BlueprintPure, Category = "UW Affinity")
	static UUWAffinityComponent* FindFor(AActor* NPC);

	/** Look up a registered component by the NPC id it reports. Null if unknown. */
	UFUNCTION(BlueprintPure, Category = "UW Affinity")
	UUWAffinityComponent* FindByNPCID(FName InNPCID) const;

	/** Ids of every NPC currently registered. */
	UFUNCTION(BlueprintPure, Category = "UW Affinity")
	TArray<FName> GetRegisteredNPCIDs() const;

	// ========== Registration (called by the component) ==========

	/**
	 * Register a component and hand it any state a load restored before its NPC
	 * existed. Safe to call twice for the same component.
	 */
	void RegisterComponent(UUWAffinityComponent* Component);

	/**
	 * Unregister a component, keeping a snapshot of its state so an NPC that is
	 * streamed out and back in does not forget who it likes.
	 */
	void UnregisterComponent(UUWAffinityComponent* Component);

	// ========== IUWModuleSaveable ==========

	virtual FName GetSaveKey() const override { return FName(TEXT("Affinity")); }
	virtual void WriteSaveData(FMemoryWriter& Ar) override;
	virtual void ReadSaveData(FMemoryReader& Ar) override;

	// ========== UGameInstanceSubsystem ==========

	virtual void Deinitialize() override;

private:
	/**
	 * Live components, keyed by the id they report.
	 *
	 * Not a UPROPERTY, following the same reasoning as UWAffinityComponent's own
	 * maps: these are weak references that must not keep a despawned NPC alive.
	 */
	TMap<FName, TWeakObjectPtr<UUWAffinityComponent>> Registered;

	/**
	 * Rows for NPCs that are not present right now: restored from a save before
	 * the NPC spawned, or snapshotted when it was unregistered.
	 */
	TMap<FName, TArray<FUWAffinitySaveEntry>> Detached;
};
