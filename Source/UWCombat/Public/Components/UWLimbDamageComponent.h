// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWLimbDamageComponent.generated.h"

/**
 * Hit direction relative to the target
 */
UENUM(BlueprintType)
enum class EUWHitDirection : uint8
{
	Front,
	Back,
	Left,
	Right
};

/**
 * Limb region for hit react selection
 */
UENUM(BlueprintType)
enum class EUWLimbRegion : uint8
{
	Head,
	Torso,
	LeftArm,
	RightArm,
	LeftLeg,
	RightLeg
};

/**
 * Per-limb damage state
 */
USTRUCT(BlueprintType)
struct UWCOMBAT_API FUWLimbState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Limb")
	EUWLimbRegion Region = EUWLimbRegion::Torso;

	/** Bone names that map to this limb region */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Limb")
	TArray<FName> BoneNames;

	/** Damage multiplier for this limb (headshots = 2x, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Limb", meta = (ClampMin = "0.1"))
	float DamageMultiplier = 1.0f;

	/** Hit count on this limb */
	UPROPERTY(BlueprintReadOnly, Category = "Limb")
	int32 HitCount = 0;

	/** Threshold hits before limb is incapacitated */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Limb", meta = (ClampMin = "1"))
	int32 IncapacitateThreshold = 5;

	/** Is this limb incapacitated? */
	UPROPERTY(BlueprintReadOnly, Category = "Limb")
	bool bIncapacitated = false;

	/** Physical animation profile name to enable on hit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Limb")
	FName PhysicalAnimProfile;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnLimbHit, EUWLimbRegion, Region, EUWHitDirection, Direction, float, Damage, FName, BoneName);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLimbIncapacitated, EUWLimbRegion, Region);

/**
 * Per-limb damage tracking with directional hit detection.
 * Inspired by SurvivalHorrorProject's BoneHitReactMap + directional hit system.
 *
 * Features:
 * - Maps bone names to limb regions
 * - Per-limb damage multipliers (headshots, weak points)
 * - Directional hit detection (front/back/left/right)
 * - Limb incapacitation (e.g., leg damage → crawling)
 * - Physical animation profile triggers per limb
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWCOMBAT_API UUWLimbDamageComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWLimbDamageComponent();

	/** Limb definitions */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|LimbDamage")
	TArray<FUWLimbState> Limbs;

	// --- API ---

	/**
	 * Process a hit on a specific bone. Returns the damage multiplier for that limb.
	 * Also determines hit direction and broadcasts events.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|LimbDamage")
	float ProcessBoneHit(FName BoneName, float BaseDamage, FVector HitLocation, AActor* DamageInstigator);

	/** Get the limb region for a bone name */
	UFUNCTION(BlueprintPure, Category = "UW|LimbDamage")
	EUWLimbRegion GetLimbForBone(FName BoneName) const;

	/** Get hit direction from damage source */
	UFUNCTION(BlueprintPure, Category = "UW|LimbDamage")
	EUWHitDirection GetHitDirection(FVector HitLocation, AActor* DamageInstigator) const;

	/** Is a limb incapacitated? */
	UFUNCTION(BlueprintPure, Category = "UW|LimbDamage")
	bool IsLimbIncapacitated(EUWLimbRegion Region) const;

	/** Get hit count for a limb */
	UFUNCTION(BlueprintPure, Category = "UW|LimbDamage")
	int32 GetLimbHitCount(EUWLimbRegion Region) const;

	/** Get limb state */
	UFUNCTION(BlueprintPure, Category = "UW|LimbDamage")
	bool GetLimbState(EUWLimbRegion Region, FUWLimbState& OutState) const;

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "UW|LimbDamage")
	FOnLimbHit OnLimbHit;

	UPROPERTY(BlueprintAssignable, Category = "UW|LimbDamage")
	FOnLimbIncapacitated OnLimbIncapacitated;

protected:
	virtual void BeginPlay() override;

private:
	/** Bone-to-limb lookup cache */
	TMap<FName, int32> BoneToLimbIndex;

	void BuildBoneLookup();
	void InitializeDefaultLimbs();
	int32 FindLimbIndex(EUWLimbRegion Region) const;
};
