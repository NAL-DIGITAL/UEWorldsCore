// Copyright NALWorlds Team. All Rights Reserved.
//
// Ported from ByTalent/TalentCore/Settings/TCObjectBehaviourRules.h
// Tag-based ObjectTag × SurfaceTag placement rules (e.g. "can a chair be placed
// on a floor?", "should a couch snap to a wall?"). Used by UWCreator's
// UUWPlacementComponent and consultable by AI Editor / Lua at runtime.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "UWPlacementRules.generated.h"

/**
 * Resolved behavior for a single ObjectTag × SurfaceTag pair.
 * Output of UWPlacementRules::GetBehavior().
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWPlacementBehavior
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "UW|Placement")
	bool bCanMove = false;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Placement")
	bool bCanRotate = false;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Placement")
	bool bInvertRotation = false;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Placement")
	bool bKeepZ = false;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Placement")
	bool bAttachToSocket = false;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Placement")
	bool bSnapToSurface = false;
};

/**
 * One rule: "objects matching X can be placed on surfaces matching Y, with behavior Z".
 * Higher Priority wins when multiple rules match an ObjectTag × SurfaceTag pair.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWPlacementRule
{
	GENERATED_BODY()

	UPROPERTY(Config, EditAnywhere, Category = "UW|Placement")
	bool bCanMove = true;

	UPROPERTY(Config, EditAnywhere, Category = "UW|Placement")
	bool bCanRotate = true;

	UPROPERTY(Config, EditAnywhere, Category = "UW|Placement")
	bool bInvertRotation = false;

	UPROPERTY(Config, EditAnywhere, Category = "UW|Placement")
	bool bKeepZ = false;

	UPROPERTY(Config, EditAnywhere, Category = "UW|Placement")
	bool bAttachToSocket = false;

	UPROPERTY(Config, EditAnywhere, Category = "UW|Placement")
	bool bSnapToSurface = true;

	/** Surface tags this rule allows objects to be placed on. */
	UPROPERTY(Config, EditAnywhere, Category = "UW|Placement", meta = (AdvancedDisplay))
	FGameplayTagContainer AllowedSurfaces;

	UPROPERTY(Config, EditAnywhere, Category = "UW|Placement")
	int32 Priority = 0;
};

USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWPlacementRuleSet
{
	GENERATED_BODY()

	UPROPERTY(Config, EditAnywhere, Category = "UW|Placement")
	FUWPlacementRule Rule;

	/** Object tags this rule applies to (e.g. UW.Taxonomy.Category.Furniture.Chair). */
	UPROPERTY(Config, EditAnywhere, Category = "UW|Placement")
	FGameplayTagContainer ApplicableObjects;
};

USTRUCT()
struct FUWPlacementRuleCache
{
	GENERATED_BODY()

	// Key format: "ObjectTagString:SurfaceTagString"
	UPROPERTY()
	TMap<FName, FUWPlacementBehavior> PairBehaviors;

	static FName GetPairKey(const FGameplayTag& ObjectTag, const FGameplayTag& SurfaceTag)
	{
		return FName(*FString::Printf(TEXT("%s:%s"), *ObjectTag.ToString(), *SurfaceTag.ToString()));
	}
};

/**
 * Developer settings configuring all ObjectTag × SurfaceTag placement rules.
 * Stored in Config/DefaultUWPlacement.ini (see [Config] specifier below).
 *
 * Three-axis classification reminder:
 *   - Taxonomy (what IS)       — e.g. UW.Taxonomy.Category.Furniture.Chair
 *   - Property (what HAS)      — e.g. UW.Property.Heavy
 *   - Affordance (what CAN DO) — e.g. UW.Affordance.Sittable
 *
 * Placement rules typically key on Taxonomy tags but can match any tag dimension.
 */
UCLASS(Config = UWPlacement, DefaultConfig, meta = (DisplayName = "UW Placement Rules"))
class UEWORLDSCORE_API UUWPlacementRules : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UUWPlacementRules();

	UPROPERTY(Config, EditAnywhere, Category = "UW|Placement")
	TArray<FUWPlacementRuleSet> RuleSets;

	static const UUWPlacementRules* Get();

	virtual void PostInitProperties() override;
	virtual void PostLoad() override;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	UFUNCTION(BlueprintCallable, Category = "UW|Placement")
	bool CanMove(const FGameplayTag& ObjectTag, const FGameplayTag& SurfaceTag) const;

	UFUNCTION(BlueprintCallable, Category = "UW|Placement")
	bool CanRotate(const FGameplayTag& ObjectTag, const FGameplayTag& SurfaceTag) const;

	UFUNCTION(BlueprintCallable, Category = "UW|Placement")
	bool ShouldInvertRotation(const FGameplayTag& ObjectTag, const FGameplayTag& SurfaceTag) const;

	UFUNCTION(BlueprintCallable, Category = "UW|Placement")
	bool ShouldSnapToSurface(const FGameplayTag& ObjectTag, const FGameplayTag& SurfaceTag) const;

	UFUNCTION(BlueprintCallable, Category = "UW|Placement")
	bool ShouldKeepZ(const FGameplayTag& ObjectTag, const FGameplayTag& SurfaceTag) const;

	UFUNCTION(BlueprintCallable, Category = "UW|Placement")
	bool ShouldAttachToSocket(const FGameplayTag& ObjectTag, const FGameplayTag& SurfaceTag) const;

	UFUNCTION(BlueprintCallable, Category = "UW|Placement")
	bool GetBehavior(const FGameplayTag& ObjectTag, const FGameplayTag& SurfaceTag, FUWPlacementBehavior& OutBehavior) const;

	/** Returns all surface tags where the given object can be placed. */
	UFUNCTION(BlueprintCallable, Category = "UW|Placement")
	bool GetValidSurfacesForObject(const FGameplayTag& ObjectTag, TArray<FGameplayTag>& OutSurfaceTags) const;

private:
	void BuildCache() const;
	void EnsureCacheBuilt() const;
	static bool HasMatchingTag(const FGameplayTag& Tag, const FGameplayTagContainer& Container);

	UPROPERTY(Transient)
	mutable FUWPlacementRuleCache RuleCache;

	UPROPERTY(Transient)
	mutable TMap<FGameplayTag, FGameplayTagContainer> ValidSurfacesCache;

	mutable bool bIsCacheBuilt = false;
};
