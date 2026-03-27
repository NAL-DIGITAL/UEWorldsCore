// Copyright NALWorlds Team. All Rights Reserved.

#include "Taxonomy/UWMeshClassifier.h"
#include "Taxonomy/UWAssetTaxonomy.h"
#include "Taxonomy/UWTaxonomyTags.h"
#include "Engine/StaticMesh.h"

// ---------------------------------------------------------------------------
// Material keyword → tag mapping entry
// ---------------------------------------------------------------------------
struct FMaterialKeywordMapping
{
	const TCHAR* Keyword;
	const FNativeGameplayTag* Tag;
};

// Static table of material keyword → tag mappings
static const FMaterialKeywordMapping GMaterialKeywords[] =
{
	// Wood
	{ TEXT("wood"),		&UWTags::Taxonomy_Material_Wood },
	{ TEXT("bark"),		&UWTags::Taxonomy_Material_Wood },
	{ TEXT("lumber"),	&UWTags::Taxonomy_Material_Wood },
	{ TEXT("plank"),	&UWTags::Taxonomy_Material_Wood },

	// Stone
	{ TEXT("stone"),	&UWTags::Taxonomy_Material_Stone },
	{ TEXT("rock"),		&UWTags::Taxonomy_Material_Stone },
	{ TEXT("marble"),	&UWTags::Taxonomy_Material_Stone },
	{ TEXT("granite"),	&UWTags::Taxonomy_Material_Stone },
	{ TEXT("brick"),	&UWTags::Taxonomy_Material_Stone },

	// Metal
	{ TEXT("metal"),	&UWTags::Taxonomy_Material_Metal },
	{ TEXT("iron"),		&UWTags::Taxonomy_Material_Metal },
	{ TEXT("steel"),	&UWTags::Taxonomy_Material_Metal },
	{ TEXT("copper"),	&UWTags::Taxonomy_Material_Metal },
	{ TEXT("bronze"),	&UWTags::Taxonomy_Material_Metal },
	{ TEXT("gold"),		&UWTags::Taxonomy_Material_Metal },
	{ TEXT("silver"),	&UWTags::Taxonomy_Material_Metal },

	// Glass / Crystal
	{ TEXT("glass"),		&UWTags::Taxonomy_Material_Glass },
	{ TEXT("crystal"),		&UWTags::Taxonomy_Material_Crystal },
	{ TEXT("transparent"),	&UWTags::Taxonomy_Material_Glass },
	{ TEXT("translucent"),	&UWTags::Taxonomy_Material_Glass },

	// Fabric
	{ TEXT("fabric"),	&UWTags::Taxonomy_Material_Fabric },
	{ TEXT("cloth"),	&UWTags::Taxonomy_Material_Fabric },
	{ TEXT("leather"),	&UWTags::Taxonomy_Material_Fabric },
	{ TEXT("linen"),	&UWTags::Taxonomy_Material_Fabric },
	{ TEXT("silk"),		&UWTags::Taxonomy_Material_Fabric },

	// Bone
	{ TEXT("bone"),		&UWTags::Taxonomy_Material_Bone },
	{ TEXT("ivory"),	&UWTags::Taxonomy_Material_Bone },

	// Ice
	{ TEXT("ice"),		&UWTags::Taxonomy_Material_Ice },
	{ TEXT("frost"),	&UWTags::Taxonomy_Material_Ice },
	{ TEXT("frozen"),	&UWTags::Taxonomy_Material_Ice },
	{ TEXT("snow"),		&UWTags::Taxonomy_Material_Ice },
};

// ============================================================================
// UUWMeshClassifier — ClassifyMesh
// ============================================================================

FUWClassificationResult UUWMeshClassifier::ClassifyMesh(UStaticMesh* Mesh, UUWAssetTaxonomy* Taxonomy)
{
	if (!Mesh || !Taxonomy)
	{
		return FUWClassificationResult();
	}

	const FString MeshName = Mesh->GetName();
	const FBox BoundingBox = Mesh->GetBoundingBox();

	// Gather material names for the taxonomy subsystem's ClassifyFull
	TArray<FString> MaterialNames;
	const TArray<FStaticMaterial>& StaticMaterials = Mesh->GetStaticMaterials();
	MaterialNames.Reserve(StaticMaterials.Num());
	for (const FStaticMaterial& Mat : StaticMaterials)
	{
		if (Mat.MaterialInterface)
		{
			MaterialNames.Add(Mat.MaterialInterface->GetName());
		}
	}

	// Base classification from taxonomy subsystem (name rules + geometry filter + material heuristics)
	FUWClassificationResult NameResult = Taxonomy->ClassifyFull(MeshName, BoundingBox, MaterialNames);

	// Additional material analysis from this classifier (broader keyword set)
	const FGameplayTagContainer MaterialTags = AnalyzeMaterials(Mesh);

	// Geometry heuristics (confirmatory — currently minimal)
	const FGameplayTagContainer GeometryTags = AnalyzeGeometry(BoundingBox);

	// Size classification
	FGameplayTag SizeTag;
	if (BoundingBox.IsValid)
	{
		SizeTag = UUWAssetTaxonomy::ClassifySize(BoundingBox);
	}

	// Merge everything together
	return MergeResults(NameResult, GeometryTags, MaterialTags, SizeTag);
}

// ============================================================================
// UUWMeshClassifier — ClassifyByName
// ============================================================================

FUWClassificationResult UUWMeshClassifier::ClassifyByName(const FString& MeshName, UUWAssetTaxonomy* Taxonomy)
{
	if (MeshName.IsEmpty() || !Taxonomy)
	{
		return FUWClassificationResult();
	}

	return Taxonomy->ClassifyByName(MeshName);
}

// ============================================================================
// UUWMeshClassifier — BatchClassify
// ============================================================================

TArray<FUWClassificationResult> UUWMeshClassifier::BatchClassify(
	const TArray<UStaticMesh*>& Meshes, UUWAssetTaxonomy* Taxonomy)
{
	TArray<FUWClassificationResult> Results;
	Results.Reserve(Meshes.Num());

	for (UStaticMesh* Mesh : Meshes)
	{
		Results.Add(ClassifyMesh(Mesh, Taxonomy));
	}

	return Results;
}

// ============================================================================
// UUWMeshClassifier — AnalyzeMaterials
// ============================================================================

FGameplayTagContainer UUWMeshClassifier::AnalyzeMaterials(UStaticMesh* Mesh)
{
	FGameplayTagContainer Tags;

	if (!Mesh)
	{
		return Tags;
	}

	const TArray<FStaticMaterial>& StaticMaterials = Mesh->GetStaticMaterials();

	for (const FStaticMaterial& Mat : StaticMaterials)
	{
		// Try the material interface name first, fall back to slot name
		FString MatName;
		if (Mat.MaterialInterface)
		{
			MatName = Mat.MaterialInterface->GetName();
		}
		else
		{
			MatName = Mat.MaterialSlotName.ToString();
		}

		if (MatName.IsEmpty())
		{
			continue;
		}

		// Tokenize material name: lowercase, split on _ and -
		MatName.ToLowerInline();
		MatName.ReplaceInline(TEXT("_"), TEXT(" "));
		MatName.ReplaceInline(TEXT("-"), TEXT(" "));
		MatName.ReplaceInline(TEXT("."), TEXT(" "));

		TArray<FString> Tokens;
		MatName.ParseIntoArrayWS(Tokens);

		// Check each token against the keyword table
		for (const FString& Token : Tokens)
		{
			for (const FMaterialKeywordMapping& Mapping : GMaterialKeywords)
			{
				if (Token == Mapping.Keyword)
				{
					Tags.AddTag(Mapping.Tag->GetTag());
					break; // One keyword match per token is enough
				}
			}
		}

		// Also check via substring contains for compound names (e.g., "M_Woodgrain")
		for (const FMaterialKeywordMapping& Mapping : GMaterialKeywords)
		{
			if (MatName.Contains(Mapping.Keyword))
			{
				Tags.AddTag(Mapping.Tag->GetTag());
			}
		}
	}

	return Tags;
}

// ============================================================================
// UUWMeshClassifier — AnalyzeGeometry
// ============================================================================

FGameplayTagContainer UUWMeshClassifier::AnalyzeGeometry(const FBox& BoundingBox)
{
	FGameplayTagContainer Tags;

	// Geometry analysis is primarily used for rule filtering (AspectRatioRange, VolumeRange
	// on FUWTaxonomyRule). Direct geometry-to-tag mapping is minimal because name-based
	// rules are the primary classification source.
	//
	// The bounding box shape information is already consumed by:
	// - MatchesRule() in UUWAssetTaxonomy (aspect ratio / volume range checks)
	// - ClassifySize() for size tag assignment
	//
	// Future extensions could add shape-hint tags here (e.g., "vertical", "flat")
	// if name-based classification proves insufficient for certain asset categories.

	return Tags;
}

// ============================================================================
// UUWMeshClassifier — MergeResults
// ============================================================================

FUWClassificationResult UUWMeshClassifier::MergeResults(
	const FUWClassificationResult& NameResult,
	const FGameplayTagContainer& GeometryTags,
	const FGameplayTagContainer& MaterialTags,
	FGameplayTag SizeTag)
{
	FUWClassificationResult Result = NameResult;

	// Append geometry-derived tags (currently empty, but future-proofed)
	Result.Tags.AppendTags(GeometryTags);

	// Append material-derived tags (may add tags not found by name rules)
	Result.Tags.AppendTags(MaterialTags);

	// Set size tag (overwrite — classifier has final say on size)
	if (SizeTag.IsValid())
	{
		// Remove any existing size tags first to avoid duplicates
		const FGameplayTag SizeParent = FGameplayTag::RequestGameplayTag(
			FName(TEXT("UW.Taxonomy.Size")), false);
		if (SizeParent.IsValid())
		{
			FGameplayTagContainer ExistingSizeTags = Result.Tags.Filter(
				FGameplayTagContainer(SizeParent));
			Result.Tags.RemoveTags(ExistingSizeTags);
		}

		Result.SizeTag = SizeTag;
		Result.Tags.AddTag(SizeTag);
	}

	// Confidence boost: if name rules matched AND materials corroborate, increase confidence
	if (Result.Confidence > 0.0f && MaterialTags.Num() > 0)
	{
		// Check if any material tag was already present from name rules (corroboration)
		bool bCorroborated = false;
		for (const FGameplayTag& MatTag : MaterialTags)
		{
			if (NameResult.Tags.HasTag(MatTag))
			{
				bCorroborated = true;
				break;
			}
		}

		if (bCorroborated)
		{
			// Material evidence confirms name-based classification — boost confidence
			Result.Confidence = FMath::Clamp(Result.Confidence + 0.15f, 0.0f, 1.0f);
		}
		else
		{
			// Material adds new info — small confidence bump
			Result.Confidence = FMath::Clamp(Result.Confidence + 0.05f, 0.0f, 1.0f);
		}
	}

	return Result;
}

// ============================================================================
// ClassifyFromLabel — bridges vision model labels to taxonomy tags
// ============================================================================

FUWClassificationResult UUWMeshClassifier::ClassifyFromLabel(const FString& Label, UDataTable* MappingTable)
{
	FUWClassificationResult Result;

	if (Label.IsEmpty() || !MappingTable)
	{
		return Result;
	}

	const FString NormalizedLabel = Label.ToLower().TrimStartAndEnd();

	// Find best matching row: highest priority among matching labels
	const FUWLabelTaxonomyMapping* BestMatch = nullptr;

	MappingTable->ForeachRow<FUWLabelTaxonomyMapping>(
		TEXT("ClassifyFromLabel"),
		[&](const FName& RowName, const FUWLabelTaxonomyMapping& Row)
		{
			const FString NormalizedRowLabel = Row.Label.ToLower().TrimStartAndEnd();

			// Substring match (bidirectional): "wooden chair" matches "chair" and vice versa
			if (NormalizedLabel.Contains(NormalizedRowLabel) || NormalizedRowLabel.Contains(NormalizedLabel))
			{
				if (!BestMatch || Row.Priority > BestMatch->Priority)
				{
					BestMatch = &Row;
				}
			}
		});

	if (BestMatch)
	{
		Result.Tags = BestMatch->AssignedTags;
		Result.PrimaryCategory = BestMatch->PrimaryCategory;
		Result.Confidence = 0.8f; // Vision-model labels are high confidence
		Result.MatchedPatterns.Add(FString::Printf(TEXT("Label: %s → %s"), *Label, *BestMatch->Label));
	}
	else
	{
		// Fallback: try to construct a tag from the label directly
		// "wooden chair" → "UW.Taxonomy.Furniture.Chair" (if it exists)
		const FString TagCandidate = FString::Printf(TEXT("UW.Taxonomy.%s"),
			*NormalizedLabel.Replace(TEXT(" "), TEXT(".")));
		FGameplayTag CandidateTag = FGameplayTag::RequestGameplayTag(FName(*TagCandidate), false);

		if (CandidateTag.IsValid())
		{
			Result.Tags.AddTag(CandidateTag);
			Result.PrimaryCategory = CandidateTag;
			Result.Confidence = 0.3f; // Low confidence for auto-constructed tag
			Result.MatchedPatterns.Add(FString::Printf(TEXT("Auto: %s → %s"), *Label, *TagCandidate));
		}
	}

	return Result;
}
