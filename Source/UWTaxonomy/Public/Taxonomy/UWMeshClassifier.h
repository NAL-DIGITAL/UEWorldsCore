// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Taxonomy/UWTaxonomyTypes.h"
#include "UWMeshClassifier.generated.h"

class UStaticMesh;
class UUWAssetTaxonomy;

/**
 * Deterministic mesh classifier.
 * Combines name-based taxonomy lookup with geometry heuristics.
 * No ML/LLM needed — purely rule-based.
 *
 * Classification pipeline:
 * 1. Name tokenization and taxonomy rule matching
 * 2. Bounding box geometry analysis (aspect ratio, volume)
 * 3. Material name keyword extraction
 * 4. Size classification from bounding box
 * 5. Tag merging and confidence scoring
 * 6. Wrapper class resolution from final tag set
 */
UCLASS(BlueprintType)
class UWTAXONOMY_API UUWMeshClassifier : public UObject
{
	GENERATED_BODY()

public:
	/** Full classification of a static mesh (name + geometry + materials) */
	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy|Classifier")
	static FUWClassificationResult ClassifyMesh(UStaticMesh* Mesh, UUWAssetTaxonomy* Taxonomy);

	/** Classify by name only (fast path for when mesh isn't loaded yet) */
	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy|Classifier")
	static FUWClassificationResult ClassifyByName(const FString& MeshName, UUWAssetTaxonomy* Taxonomy);

	/** Batch classify all meshes */
	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy|Classifier")
	static TArray<FUWClassificationResult> BatchClassify(const TArray<UStaticMesh*>& Meshes, UUWAssetTaxonomy* Taxonomy);

	/**
	 * Classify from a vision-model label string (e.g., "wooden chair").
	 * Bridges CLIP/Florence output to the UW.Taxonomy tag hierarchy via
	 * a DataTable of FUWLabelTaxonomyMapping rows.
	 *
	 * @param Label The raw label from the vision model.
	 * @param MappingTable DataTable with FUWLabelTaxonomyMapping rows.
	 * @return Classification result with tags and confidence.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy|Classifier")
	static FUWClassificationResult ClassifyFromLabel(const FString& Label, UDataTable* MappingTable);

private:
	/** Extract material-based tags from mesh material slots */
	static FGameplayTagContainer AnalyzeMaterials(UStaticMesh* Mesh);

	/** Geometry heuristics: analyze bounding box shape */
	static FGameplayTagContainer AnalyzeGeometry(const FBox& BoundingBox);

	/** Merge classification results from multiple sources with priority */
	static FUWClassificationResult MergeResults(
		const FUWClassificationResult& NameResult,
		const FGameplayTagContainer& GeometryTags,
		const FGameplayTagContainer& MaterialTags,
		FGameplayTag SizeTag);
};
