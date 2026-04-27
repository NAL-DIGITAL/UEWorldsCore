// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Engine/DataTable.h"
#include "UWTaxonomyTypes.generated.h"

/**
 * Single rule in the taxonomy database.
 * Maps name patterns and geometry hints to tags.
 * Inherits FTableRowBase so rules can be loaded from DataTables.
 */
USTRUCT(BlueprintType)
struct UWTAXONOMY_API FUWTaxonomyRule : public FTableRowBase
{
	GENERATED_BODY()

	/** Pattern to match against mesh name/path (supports wildcards: *tree*, *SM_Rock*) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taxonomy")
	FString NamePattern;

	/** Tags assigned when this rule matches */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taxonomy")
	FGameplayTagContainer AssignedTags;

	/** Priority — higher priority rules override lower ones on conflict */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taxonomy")
	int32 Priority = 0;

	/** Optional: bounding box aspect ratio range (for geometry classification) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taxonomy")
	FVector2D AspectRatioRange = FVector2D(0.0f, 100.0f);

	/** Optional: volume range in cm^3 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taxonomy")
	FVector2D VolumeRange = FVector2D(0.0f, 1e12f);

	/** Optional: additional name keywords that must be present (AND logic) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taxonomy")
	TArray<FString> RequiredKeywords;

	/** Optional: keywords that disqualify this rule */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taxonomy")
	TArray<FString> ExcludedKeywords;
};

/** Result of classifying a mesh */
USTRUCT(BlueprintType)
struct UWTAXONOMY_API FUWClassificationResult
{
	GENERATED_BODY()

	/** All assigned tags (merged from all matching rules) */
	UPROPERTY(BlueprintReadOnly, Category = "Taxonomy")
	FGameplayTagContainer Tags;

	/** Primary category tag (highest-priority Category.* tag) */
	UPROPERTY(BlueprintReadOnly, Category = "Taxonomy")
	FGameplayTag PrimaryCategory;

	/** Confidence: 0 = no rules matched (generic), 1 = exact match */
	UPROPERTY(BlueprintReadOnly, Category = "Taxonomy")
	float Confidence = 0.0f;

	/** Which rules matched (for debugging) */
	UPROPERTY(BlueprintReadOnly, Category = "Taxonomy")
	TArray<FString> MatchedPatterns;

	/** Recommended UWPrimitive subclass to wrap into (soft path — resolved at runtime).
	 *  Uses FSoftClassPath because UEWorldsCore cannot depend on UEWorldsGameplay. */
	UPROPERTY(BlueprintReadOnly, Category = "Taxonomy")
	FSoftClassPath RecommendedWrapperClass;

	/** Size classification */
	UPROPERTY(BlueprintReadOnly, Category = "Taxonomy")
	FGameplayTag SizeTag;
};

/**
 * Maps a vision-model label (e.g., "wooden chair") to taxonomy tags.
 * Used by ClassifyFromLabel() to bridge CLIP/Florence output to the
 * UW.Taxonomy tag hierarchy. Loaded from a DataTable.
 */
USTRUCT(BlueprintType)
struct UWTAXONOMY_API FUWLabelTaxonomyMapping : public FTableRowBase
{
	GENERATED_BODY()

	/** The vision-model label to match (case-insensitive substring match) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taxonomy")
	FString Label;

	/** Tags to assign when this label matches */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taxonomy")
	FGameplayTagContainer AssignedTags;

	/** Primary category tag for this label */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taxonomy")
	FGameplayTag PrimaryCategory;

	/** Priority — higher priority mappings win on conflict */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taxonomy")
	int32 Priority = 0;
};

/** Tag-to-property mapping: when a tag is present, apply these property defaults */
USTRUCT(BlueprintType)
struct UWTAXONOMY_API FUWTagPropertyMapping
{
	GENERATED_BODY()

	/** Tag that triggers this mapping */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taxonomy")
	FGameplayTag TriggerTag;

	/** Class to wrap into — FSoftClassPath resolved at runtime */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taxonomy")
	FSoftClassPath WrapperClass;

	/** Default properties to set on the wrapper actor */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taxonomy")
	TMap<FString, FString> DefaultProperties;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taxonomy")
	bool bEnableCollision = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taxonomy")
	bool bEnablePhysics = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taxonomy")
	FName CollisionProfile = NAME_None;
};
