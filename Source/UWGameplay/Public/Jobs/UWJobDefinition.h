// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UWJobDefinition.generated.h"

class AActor;
class UTexture2D;

/**
 * UWJobDefinition — Static description of a job in the career system.
 *
 * One asset per job (e.g. "DA_Job_Cashier", "DA_Job_Pilot"). Holds all data
 * the UWJobSubsystem needs to start a shift, dispatch quest tasks, pay the
 * player at clock-out, and gate higher-tier jobs behind prerequisites.
 *
 * NOTE on cross-module references:
 *   - PaycheckCurrencyID is FName, not FGameplayTag, because UWEconomySubsystem
 *     already keys currency tables on FName.
 *   - JobTaskQuestIDs are FNames matching UUWQuest::QuestID. At run time
 *     UWJobSubsystem resolves each one with UUWQuest::FindByID and accepts it
 *     on the player's UUWQuestComponent; the data asset stores identifiers
 *     only, so job assets do not hard-reference quest assets.
 *   - UniformItemIDs are FName item IDs from UWInventory.
 *   - EmployerNPCClass is a soft class so it can reference any actor (incl.
 *     game-feature-provided types) without forcing a hard module dep.
 */
UCLASS(BlueprintType)
class UWGAMEPLAY_API UUWJobDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Stable lookup key. Must be unique across all job assets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Job|Identity")
	FName JobID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Job|Identity")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Job|Identity", meta = (MultiLine = "true"))
	FText Description;

	/** 0 = entry-level. Used for promotion gating and UI sorting. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Job|Career", meta = (ClampMin = "0"))
	int32 Tier = 0;

	/** All listed jobs must have at least one completed shift before this one is accepted. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Job|Career")
	TArray<FName> PrerequisiteJobs;

	// ========== Shift Configuration ==========

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Job|Shift", meta = (ClampMin = "0.5"))
	float ShiftDurationMinutes = 10.f;

	/** Currency ID (FName key into UWEconomySubsystem currency table). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Job|Shift")
	FName PaycheckCurrencyID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Job|Shift", meta = (ClampMin = "0"))
	int64 PaycheckAmount = 100;

	/** XP awarded once at shift-complete, applied to UWLevelingComponent if present. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Job|Shift", meta = (ClampMin = "0.0"))
	float XPRewardOnShiftComplete = 100.f;

	// ========== Tasks ==========

	/** Quest template IDs dispatched on shift start.  Kept as FName to avoid a hard dep on UWProgression types in this header. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Job|Tasks")
	TArray<FName> JobTaskQuestIDs;

	/** Item IDs (UWInventory) given as a uniform on clock-in.  Removed on clock-out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Job|Equipment")
	TArray<FName> UniformItemIDs;

	// ========== World Placement ==========

	/** World locations the player can teleport to on shift start (e.g. clock-in points). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Job|Placement")
	TArray<FVector> WorkLocations;

	/** Optional NPC actor that handles dialogue / hand-out for this job. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Job|Placement")
	TSoftClassPtr<AActor> EmployerNPCClass;

	// ========== UI ==========

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Job|UI")
	TSoftObjectPtr<UTexture2D> JobIconTexture;
};
