// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "GameFramework/OnlineReplStructs.h"
#include "UWPetSpeciesData.generated.h"

class AActor;
class UStaticMesh;

// Forward declared — AUWPetCompanion lives in UWAI/Public/Companion/UWPetCompanion.h
class AUWPetCompanion;

/**
 * Stage progression: Egg → Baby → Adult → Elder.
 * Used as an array index into FUWPetSpeciesData::BaseStatsByStage.
 */
UENUM(BlueprintType)
enum class EUWPetStage : uint8
{
	Egg   UMETA(DisplayName = "Egg"),
	Baby  UMETA(DisplayName = "Baby"),
	Adult UMETA(DisplayName = "Adult"),
	Elder UMETA(DisplayName = "Elder")
};

/**
 * Rarity tier — purely cosmetic / drop-rate flag, has no direct gameplay effect
 * but is exposed so loot tables and UI can colour-code species.
 */
UENUM(BlueprintType)
enum class EUWPetRarity : uint8
{
	Common,
	Rare,
	Epic,
	Legendary,
	Mythic
};

/**
 * Per-stage stat block. One entry per EUWPetStage in BaseStatsByStage.
 */
USTRUCT(BlueprintType)
struct UWAI_API FUWPetStats
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Stats")
	float Health = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Stats")
	float Speed = 400.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Stats")
	float Damage = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Stats")
	float Loyalty = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Stats")
	float Hunger = 0.f;
};

/**
 * Conditions that must ALL be satisfied for a pet to evolve to its next stage.
 * Empty struct → no requirements; species cannot evolve past current stage.
 */
USTRUCT(BlueprintType)
struct UWAI_API FUWEvolutionCondition
{
	GENERATED_BODY()

	/** Required tag on the pet (e.g. UW.Pet.Bond.Strong). Ignored when empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Evolution")
	FGameplayTag Tag;

	/** Minimum pet level required (0 = any). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Evolution", meta = (ClampMin = "0"))
	int32 RequiredLevel = 0;

	/** Cumulative real-time hours the pet must have been alive (0 = any). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Evolution", meta = (ClampMin = "0.0"))
	float RequiredHoursAlive = 0.f;
};

/**
 * Run-time instance of a hatched pet, owned by a player.
 * Stored in UWPetSchoolSubsystem::StoredPets and serialized via IUWModuleSaveable.
 */
USTRUCT(BlueprintType)
struct UWAI_API FUWPetInstance
{
	GENERATED_BODY()

	/** Stable identity. Generated when the pet is first created. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Pet|Instance")
	FGuid InstanceID;

	/** Species lookup key (matches UUWPetSpeciesData::SpeciesID). */
	UPROPERTY(BlueprintReadOnly, Category = "UW Pet|Instance")
	FName SpeciesID;

	/** 0=Egg, 1=Baby, 2=Adult, 3=Elder — index into BaseStatsByStage. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Pet|Instance")
	int32 Stage = 1;

	/** Current effective stats (base + level scaling, applied at evolve/level). */
	UPROPERTY(BlueprintReadOnly, Category = "UW Pet|Instance")
	FUWPetStats CurrentStats;

	/** XP-driven level. Independent of Stage. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Pet|Instance")
	int32 Level = 1;

	/** Total real-time hours alive — drives evolution checks. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Pet|Instance")
	float HoursAlive = 0.f;

	/** Player who currently owns this pet. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Pet|Instance")
	FUniqueNetIdRepl OwnerID;
};

/**
 * Run-time instance of an unhatched egg.
 * Stored in UWPetSchoolSubsystem::HatchingEggs while progress < 1.0.
 */
USTRUCT(BlueprintType)
struct UWAI_API FUWEggInstance
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "UW Pet|Egg")
	FGuid EggID;

	UPROPERTY(BlueprintReadOnly, Category = "UW Pet|Egg")
	FName SpeciesID;

	/** 0..1 hatch progress. Reaches 1.0 → subsystem promotes egg to FUWPetInstance(stage=Baby). */
	UPROPERTY(BlueprintReadOnly, Category = "UW Pet|Egg")
	float HatchProgress = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "UW Pet|Egg")
	FUniqueNetIdRepl OwnerID;

	/** When the egg was first placed in the world. Used for offline progression. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Pet|Egg")
	FDateTime StartTime;
};

/**
 * UWPetSpeciesData — Static data describing a pet species.
 *
 * One asset per species (e.g. "DA_Pet_Dragon", "DA_Pet_Phoenix"). Indexed by
 * SpeciesID at runtime via UWPetSchoolSubsystem::SpeciesDatabase.
 *
 * BaseStatsByStage MUST contain exactly 4 entries, one per EUWPetStage.
 */
UCLASS(BlueprintType)
class UWAI_API UUWPetSpeciesData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Stable lookup key. Must be unique across all species assets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pet|Identity")
	FName SpeciesID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pet|Identity")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pet|Identity", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pet|Identity")
	EUWPetRarity Rarity = EUWPetRarity::Common;

	/** Stat block for each life-cycle stage. Index = (int32)EUWPetStage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pet|Stats")
	TArray<FUWPetStats> BaseStatsByStage;

	/** All conditions must be true to advance to the next stage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pet|Evolution")
	TArray<FUWEvolutionCondition> EvolutionRequirements;

	/** Compatible breeding partners. Empty array = species cannot breed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pet|Breeding")
	TArray<TSoftObjectPtr<UUWPetSpeciesData>> BreedingPairs;

	/**
	 * Companion actor class spawned when an egg of this species hatches.
	 * Soft pointer to avoid pulling the actor into memory until the pet exists.
	 * NOTE: AUWPetCompanion lives in this same module — soft class is used for
	 * data-asset friendliness, not because the type is missing.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pet|Spawn")
	TSoftClassPtr<AUWPetCompanion> PetCompanionClass;

	/** Real seconds for the egg to hatch. Used by AUWPetEgg server timer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pet|Spawn", meta = (ClampMin = "1.0"))
	float HatchDurationSeconds = 600.f;

	/** Mesh shown on the AUWPetEgg actor for this species. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pet|Spawn")
	TSoftObjectPtr<UStaticMesh> EggMesh;
};
