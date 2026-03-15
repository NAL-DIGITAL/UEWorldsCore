// Copyright NALWorlds Team. All Rights Reserved.

#include "Taxonomy/UWAssetTaxonomy.h"
#include "Taxonomy/UWTaxonomyTags.h"
#include "Engine/StaticMesh.h"

// ---------------------------------------------------------------------------
// Helper: build a tag by name string (avoids needing to reference every extern)
// ---------------------------------------------------------------------------
static FGameplayTag GetTag(const TCHAR* TagName)
{
	return FGameplayTag::RequestGameplayTag(FName(TagName), false);
}

// ---------------------------------------------------------------------------
// Helper: build a tag container from variadic tag name list
// ---------------------------------------------------------------------------
static FGameplayTagContainer MakeTagContainer(std::initializer_list<const TCHAR*> TagNames)
{
	FGameplayTagContainer Container;
	for (const TCHAR* Name : TagNames)
	{
		FGameplayTag Tag = GetTag(Name);
		if (Tag.IsValid())
		{
			Container.AddTag(Tag);
		}
	}
	return Container;
}

// ---------------------------------------------------------------------------
// Helper: create and register a rule in one call
// ---------------------------------------------------------------------------
static FUWTaxonomyRule MakeRule(const FString& Pattern, std::initializer_list<const TCHAR*> TagNames,
	int32 Priority = 10)
{
	FUWTaxonomyRule Rule;
	Rule.NamePattern = Pattern;
	Rule.AssignedTags = MakeTagContainer(TagNames);
	Rule.Priority = Priority;
	return Rule;
}

// ============================================================================
// UUWAssetTaxonomy Implementation
// ============================================================================

void UUWAssetTaxonomy::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadDefaultRules();
	RebuildIndex();
}

// ---------------------------------------------------------------------------
// Rule Management
// ---------------------------------------------------------------------------

void UUWAssetTaxonomy::RegisterRule(const FUWTaxonomyRule& Rule)
{
	Rules.Add(Rule);
	// Append to keyword index incrementally instead of full rebuild
	const int32 RuleIdx = Rules.Num() - 1;
	FString PatternLower = Rule.NamePattern.ToLower();
	PatternLower.ReplaceInline(TEXT("*"), TEXT(" "));
	PatternLower.ReplaceInline(TEXT("_"), TEXT(" "));
	PatternLower.ReplaceInline(TEXT("-"), TEXT(" "));

	TArray<FString> Keywords;
	PatternLower.ParseIntoArrayWS(Keywords);
	for (const FString& Keyword : Keywords)
	{
		if (Keyword.Len() > 1)
		{
			KeywordIndex.FindOrAdd(Keyword).Add(RuleIdx);
		}
	}
}

void UUWAssetTaxonomy::LoadRulesFromDataTable(UDataTable* DataTable)
{
	if (!DataTable)
	{
		return;
	}

	const FString ContextString(TEXT("UWAssetTaxonomy::LoadRulesFromDataTable"));
	TArray<FUWTaxonomyRule*> RowArray;
	DataTable->GetAllRows<FUWTaxonomyRule>(ContextString, RowArray);

	for (const FUWTaxonomyRule* Row : RowArray)
	{
		if (Row)
		{
			RegisterRule(*Row);
		}
	}
}

// ---------------------------------------------------------------------------
// Property Mappings
// ---------------------------------------------------------------------------

void UUWAssetTaxonomy::RegisterTagMapping(const FUWTagPropertyMapping& Mapping)
{
	TagMappings.Add(Mapping);
}

const FUWTagPropertyMapping* UUWAssetTaxonomy::FindMappingForTag(FGameplayTag Tag) const
{
	for (const FUWTagPropertyMapping& Mapping : TagMappings)
	{
		if (Mapping.TriggerTag.MatchesTag(Tag))
		{
			return &Mapping;
		}
	}
	return nullptr;
}

// ---------------------------------------------------------------------------
// TokenizeMeshName
// ---------------------------------------------------------------------------

TArray<FString> UUWAssetTaxonomy::TokenizeMeshName(const FString& MeshName)
{
	FString Working = MeshName;

	// Strip common UE prefixes
	static const TCHAR* Prefixes[] = {
		TEXT("SM_"), TEXT("SK_"), TEXT("T_"), TEXT("MI_"), TEXT("M_"), TEXT("B_"),
		TEXT("SKM_"), TEXT("A_"), TEXT("AB_"), TEXT("BP_"), TEXT("PA_")
	};
	for (const TCHAR* Prefix : Prefixes)
	{
		if (Working.StartsWith(Prefix))
		{
			Working.RightChopInline(FCString::Strlen(Prefix));
			break; // Only strip one prefix
		}
	}

	// Split camelCase: insert space before uppercase letters preceded by lowercase
	FString Expanded;
	Expanded.Reserve(Working.Len() * 2);
	for (int32 i = 0; i < Working.Len(); ++i)
	{
		const TCHAR C = Working[i];
		if (i > 0 && FChar::IsUpper(C) && FChar::IsLower(Working[i - 1]))
		{
			Expanded.AppendChar(TEXT(' '));
		}
		Expanded.AppendChar(C);
	}

	// Replace delimiters with spaces
	Expanded.ReplaceInline(TEXT("_"), TEXT(" "));
	Expanded.ReplaceInline(TEXT("-"), TEXT(" "));
	Expanded.ReplaceInline(TEXT("."), TEXT(" "));

	// Split into tokens
	TArray<FString> RawTokens;
	Expanded.ParseIntoArrayWS(RawTokens);

	// Lowercase, filter empty and single-char
	TArray<FString> Result;
	Result.Reserve(RawTokens.Num());
	for (FString& Token : RawTokens)
	{
		Token.ToLowerInline();
		if (Token.Len() > 1)
		{
			Result.Add(MoveTemp(Token));
		}
	}

	return Result;
}

// ---------------------------------------------------------------------------
// ClassifySize
// ---------------------------------------------------------------------------

FGameplayTag UUWAssetTaxonomy::ClassifySize(const FBox& BoundingBox)
{
	const FVector Size = BoundingBox.GetSize();
	const float MaxExtent = FMath::Max3(Size.X, Size.Y, Size.Z);

	if (MaxExtent < 25.0f)
	{
		return UWTags::Taxonomy_Size_Tiny.GetTag();
	}
	if (MaxExtent < 100.0f)
	{
		return UWTags::Taxonomy_Size_Small.GetTag();
	}
	if (MaxExtent < 300.0f)
	{
		return UWTags::Taxonomy_Size_Medium.GetTag();
	}
	if (MaxExtent < 1000.0f)
	{
		return UWTags::Taxonomy_Size_Large.GetTag();
	}
	return UWTags::Taxonomy_Size_Huge.GetTag();
}

// ---------------------------------------------------------------------------
// RebuildIndex
// ---------------------------------------------------------------------------

void UUWAssetTaxonomy::RebuildIndex()
{
	KeywordIndex.Reset();
	for (int32 i = 0; i < Rules.Num(); ++i)
	{
		FString PatternLower = Rules[i].NamePattern.ToLower();
		PatternLower.ReplaceInline(TEXT("*"), TEXT(" "));
		PatternLower.ReplaceInline(TEXT("_"), TEXT(" "));
		PatternLower.ReplaceInline(TEXT("-"), TEXT(" "));

		TArray<FString> Keywords;
		PatternLower.ParseIntoArrayWS(Keywords);
		for (const FString& Keyword : Keywords)
		{
			if (Keyword.Len() > 1)
			{
				KeywordIndex.FindOrAdd(Keyword).Add(i);
			}
		}
	}
}

// ---------------------------------------------------------------------------
// MatchesRule
// ---------------------------------------------------------------------------

bool UUWAssetTaxonomy::MatchesRule(const FString& MeshName, const TArray<FString>& Tokens,
	const FUWTaxonomyRule& Rule, const FBox* BoundingBox) const
{
	// --- Pattern matching ---
	// Extract keywords from the pattern (strip wildcards)
	FString PatternLower = Rule.NamePattern.ToLower();
	PatternLower.ReplaceInline(TEXT("*"), TEXT(" "));
	PatternLower.ReplaceInline(TEXT("_"), TEXT(" "));
	PatternLower.ReplaceInline(TEXT("-"), TEXT(" "));

	TArray<FString> PatternKeywords;
	PatternLower.ParseIntoArrayWS(PatternKeywords);

	// All pattern keywords must appear in the lowercase mesh name
	const FString MeshNameLower = MeshName.ToLower();
	for (const FString& Keyword : PatternKeywords)
	{
		if (Keyword.Len() <= 1)
		{
			continue;
		}
		// Check both the full name string and the token list
		bool bFoundInName = MeshNameLower.Contains(Keyword);
		if (!bFoundInName)
		{
			bool bFoundInTokens = false;
			for (const FString& Token : Tokens)
			{
				if (Token.Contains(Keyword) || Keyword.Contains(Token))
				{
					bFoundInTokens = true;
					break;
				}
			}
			if (!bFoundInTokens)
			{
				return false;
			}
		}
	}

	// --- Required keywords ---
	for (const FString& Required : Rule.RequiredKeywords)
	{
		const FString RequiredLower = Required.ToLower();
		bool bFound = false;
		for (const FString& Token : Tokens)
		{
			if (Token == RequiredLower || Token.Contains(RequiredLower))
			{
				bFound = true;
				break;
			}
		}
		if (!bFound && !MeshNameLower.Contains(RequiredLower))
		{
			return false;
		}
	}

	// --- Excluded keywords ---
	for (const FString& Excluded : Rule.ExcludedKeywords)
	{
		const FString ExcludedLower = Excluded.ToLower();
		if (MeshNameLower.Contains(ExcludedLower))
		{
			return false;
		}
		for (const FString& Token : Tokens)
		{
			if (Token == ExcludedLower)
			{
				return false;
			}
		}
	}

	// --- Geometry constraints (optional) ---
	if (BoundingBox && BoundingBox->IsValid)
	{
		const FVector Size = BoundingBox->GetSize();
		const float Volume = Size.X * Size.Y * Size.Z;

		// Volume range check
		if (Volume < Rule.VolumeRange.X || Volume > Rule.VolumeRange.Y)
		{
			return false;
		}

		// Aspect ratio check: ratio of longest to shortest axis
		const float MinAxis = FMath::Min3(Size.X, Size.Y, Size.Z);
		const float MaxAxis = FMath::Max3(Size.X, Size.Y, Size.Z);
		const float AspectRatio = (MinAxis > KINDA_SMALL_NUMBER) ? (MaxAxis / MinAxis) : 0.0f;
		if (AspectRatio < Rule.AspectRatioRange.X || AspectRatio > Rule.AspectRatioRange.Y)
		{
			return false;
		}
	}

	return true;
}

// ---------------------------------------------------------------------------
// ClassifyByName
// ---------------------------------------------------------------------------

FUWClassificationResult UUWAssetTaxonomy::ClassifyByName(const FString& MeshName) const
{
	const TArray<FString> Tokens = TokenizeMeshName(MeshName);
	FUWClassificationResult Result;
	TArray<TPair<int32, const FUWTaxonomyRule*>> Matched;

	for (const FUWTaxonomyRule& Rule : Rules)
	{
		if (MatchesRule(MeshName, Tokens, Rule))
		{
			Matched.Add(TPair<int32, const FUWTaxonomyRule*>(Rule.Priority, &Rule));
			Result.Tags.AppendTags(Rule.AssignedTags);
			Result.MatchedPatterns.Add(Rule.NamePattern);
		}
	}

	if (Matched.Num() == 0)
	{
		Result.Confidence = 0.0f;
		return Result;
	}

	// Sort by priority descending to find primary category
	Matched.Sort([](const TPair<int32, const FUWTaxonomyRule*>& A,
		const TPair<int32, const FUWTaxonomyRule*>& B)
	{
		return A.Key > B.Key;
	});

	// Primary category = first Category.* tag from highest priority match
	const FGameplayTag CategoryParent = GetTag(TEXT("UW.Taxonomy.Category"));
	for (const auto& Pair : Matched)
	{
		for (const FGameplayTag& Tag : Pair.Value->AssignedTags)
		{
			if (Tag.MatchesTag(CategoryParent))
			{
				Result.PrimaryCategory = Tag;
				goto FoundCategory;
			}
		}
	}
FoundCategory:

	// Confidence: number of matched rules / 5, capped at 1.0
	Result.Confidence = FMath::Clamp(static_cast<float>(Matched.Num()) / 5.0f, 0.0f, 1.0f);

	// Resolve wrapper class from tags
	Result.RecommendedWrapperClass = ResolveWrapperClass(Result.Tags);

	return Result;
}

// ---------------------------------------------------------------------------
// ClassifyMesh
// ---------------------------------------------------------------------------

FUWClassificationResult UUWAssetTaxonomy::ClassifyMesh(UStaticMesh* Mesh) const
{
	if (!Mesh)
	{
		return FUWClassificationResult();
	}

	const FString MeshName = Mesh->GetName();

	// Get bounding box
	FBox BoundingBox = Mesh->GetBoundingBox();

	// Gather material names
	TArray<FString> MaterialNames;
	const TArray<FStaticMaterial>& Materials = Mesh->GetStaticMaterials();
	for (const FStaticMaterial& Mat : Materials)
	{
		if (Mat.MaterialInterface)
		{
			MaterialNames.Add(Mat.MaterialInterface->GetName());
		}
	}

	FUWClassificationResult Result = ClassifyFull(MeshName, BoundingBox, MaterialNames);

	// Add size tag from bounding box
	if (BoundingBox.IsValid)
	{
		Result.SizeTag = ClassifySize(BoundingBox);
		Result.Tags.AddTag(Result.SizeTag);
	}

	return Result;
}

// ---------------------------------------------------------------------------
// ClassifyFull
// ---------------------------------------------------------------------------

FUWClassificationResult UUWAssetTaxonomy::ClassifyFull(const FString& MeshName,
	const FBox& BoundingBox, const TArray<FString>& MaterialNames) const
{
	// Start with name-based classification
	const TArray<FString> Tokens = TokenizeMeshName(MeshName);
	FUWClassificationResult Result;
	TArray<TPair<int32, const FUWTaxonomyRule*>> Matched;

	for (const FUWTaxonomyRule& Rule : Rules)
	{
		if (MatchesRule(MeshName, Tokens, Rule, &BoundingBox))
		{
			Matched.Add(TPair<int32, const FUWTaxonomyRule*>(Rule.Priority, &Rule));
			Result.Tags.AppendTags(Rule.AssignedTags);
			Result.MatchedPatterns.Add(Rule.NamePattern);
		}
	}

	// Size classification
	if (BoundingBox.IsValid)
	{
		Result.SizeTag = ClassifySize(BoundingBox);
		Result.Tags.AddTag(Result.SizeTag);
	}

	// Material name heuristics
	for (const FString& MatName : MaterialNames)
	{
		const FString MatLower = MatName.ToLower();
		if (MatLower.Contains(TEXT("wood")))
		{
			Result.Tags.AddTag(UWTags::Taxonomy_Material_Wood.GetTag());
		}
		else if (MatLower.Contains(TEXT("stone")) || MatLower.Contains(TEXT("rock")))
		{
			Result.Tags.AddTag(UWTags::Taxonomy_Material_Stone.GetTag());
		}
		else if (MatLower.Contains(TEXT("metal")) || MatLower.Contains(TEXT("iron")) || MatLower.Contains(TEXT("steel")))
		{
			Result.Tags.AddTag(UWTags::Taxonomy_Material_Metal.GetTag());
		}
		else if (MatLower.Contains(TEXT("glass")))
		{
			Result.Tags.AddTag(UWTags::Taxonomy_Material_Glass.GetTag());
		}
		else if (MatLower.Contains(TEXT("fabric")) || MatLower.Contains(TEXT("cloth")))
		{
			Result.Tags.AddTag(UWTags::Taxonomy_Material_Fabric.GetTag());
		}
		else if (MatLower.Contains(TEXT("crystal")) || MatLower.Contains(TEXT("gem")))
		{
			Result.Tags.AddTag(UWTags::Taxonomy_Material_Crystal.GetTag());
		}
		else if (MatLower.Contains(TEXT("bone")) || MatLower.Contains(TEXT("skull")))
		{
			Result.Tags.AddTag(UWTags::Taxonomy_Material_Bone.GetTag());
		}
		else if (MatLower.Contains(TEXT("ice")) || MatLower.Contains(TEXT("frost")))
		{
			Result.Tags.AddTag(UWTags::Taxonomy_Material_Ice.GetTag());
		}
	}

	if (Matched.Num() == 0)
	{
		Result.Confidence = 0.0f;
		return Result;
	}

	// Sort by priority descending
	Matched.Sort([](const TPair<int32, const FUWTaxonomyRule*>& A,
		const TPair<int32, const FUWTaxonomyRule*>& B)
	{
		return A.Key > B.Key;
	});

	// Primary category
	const FGameplayTag CategoryParent = GetTag(TEXT("UW.Taxonomy.Category"));
	for (const auto& Pair : Matched)
	{
		for (const FGameplayTag& Tag : Pair.Value->AssignedTags)
		{
			if (Tag.MatchesTag(CategoryParent))
			{
				Result.PrimaryCategory = Tag;
				goto FoundCategory;
			}
		}
	}
FoundCategory:

	Result.Confidence = FMath::Clamp(static_cast<float>(Matched.Num()) / 5.0f, 0.0f, 1.0f);
	Result.RecommendedWrapperClass = ResolveWrapperClass(Result.Tags);

	return Result;
}

// ---------------------------------------------------------------------------
// ResolveWrapperClass
// ---------------------------------------------------------------------------

FSoftClassPath UUWAssetTaxonomy::ResolveWrapperClass(const FGameplayTagContainer& Tags) const
{
	for (const FUWTagPropertyMapping& Mapping : TagMappings)
	{
		if (Mapping.TriggerTag.IsValid() && Tags.HasTag(Mapping.TriggerTag))
		{
			return Mapping.WrapperClass;
		}
	}
	return FSoftClassPath();
}

// ---------------------------------------------------------------------------
// LoadDefaultRules — ~55 rules covering common naming conventions
// ---------------------------------------------------------------------------

void UUWAssetTaxonomy::LoadDefaultRules()
{
	Rules.Reserve(64);

	// ===== Natural: Vegetation =====

	// 1. Tree
	RegisterRule(MakeRule(TEXT("*tree*"), {
		TEXT("UW.Taxonomy.Category.Natural.Vegetation.Tree"),
		TEXT("UW.Taxonomy.Function.Destructible"),
		TEXT("UW.Taxonomy.Material.Wood")
	}, 10));

	// 2. Bush
	RegisterRule(MakeRule(TEXT("*bush*"), {
		TEXT("UW.Taxonomy.Category.Natural.Vegetation.Bush"),
		TEXT("UW.Taxonomy.Function.Decoration")
	}, 10));

	// 3. Shrub (alias for bush)
	RegisterRule(MakeRule(TEXT("*shrub*"), {
		TEXT("UW.Taxonomy.Category.Natural.Vegetation.Bush"),
		TEXT("UW.Taxonomy.Function.Decoration")
	}, 10));

	// 4. Flower
	RegisterRule(MakeRule(TEXT("*flower*"), {
		TEXT("UW.Taxonomy.Category.Natural.Vegetation.Flower"),
		TEXT("UW.Taxonomy.Function.Decoration")
	}, 10));

	// 5. Grass
	RegisterRule(MakeRule(TEXT("*grass*"), {
		TEXT("UW.Taxonomy.Category.Natural.Vegetation.Grass"),
		TEXT("UW.Taxonomy.Function.Decoration")
	}, 5));

	// ===== Natural: Rock =====

	// 6. Rock
	RegisterRule(MakeRule(TEXT("*rock*"), {
		TEXT("UW.Taxonomy.Category.Natural.Rock.Boulder"),
		TEXT("UW.Taxonomy.Function.Physics"),
		TEXT("UW.Taxonomy.Material.Stone")
	}, 10));

	// 7. Boulder
	RegisterRule(MakeRule(TEXT("*boulder*"), {
		TEXT("UW.Taxonomy.Category.Natural.Rock.Boulder"),
		TEXT("UW.Taxonomy.Function.Physics"),
		TEXT("UW.Taxonomy.Material.Stone")
	}, 10));

	// 8. Cliff
	RegisterRule(MakeRule(TEXT("*cliff*"), {
		TEXT("UW.Taxonomy.Category.Natural.Rock.Cliff"),
		TEXT("UW.Taxonomy.Function.Blocking"),
		TEXT("UW.Taxonomy.Material.Stone")
	}, 10));

	// 9. Pebble
	RegisterRule(MakeRule(TEXT("*pebble*"), {
		TEXT("UW.Taxonomy.Category.Natural.Rock.Pebble"),
		TEXT("UW.Taxonomy.Function.Pickup"),
		TEXT("UW.Taxonomy.Material.Stone")
	}, 8));

	// 10. Stone (small)
	RegisterRule(MakeRule(TEXT("*stone*"), {
		TEXT("UW.Taxonomy.Category.Natural.Rock.Pebble"),
		TEXT("UW.Taxonomy.Function.Pickup"),
		TEXT("UW.Taxonomy.Material.Stone")
	}, 8));

	// ===== Structure =====

	// 11. Wall
	RegisterRule(MakeRule(TEXT("*wall*"), {
		TEXT("UW.Taxonomy.Category.Structure.Wall"),
		TEXT("UW.Taxonomy.Function.Blocking")
	}, 10));

	// 12. Floor
	RegisterRule(MakeRule(TEXT("*floor*"), {
		TEXT("UW.Taxonomy.Category.Structure.Floor"),
		TEXT("UW.Taxonomy.Function.Blocking")
	}, 10));

	// 13. Ground
	RegisterRule(MakeRule(TEXT("*ground*"), {
		TEXT("UW.Taxonomy.Category.Structure.Floor"),
		TEXT("UW.Taxonomy.Function.Blocking")
	}, 10));

	// 14. Ceiling
	RegisterRule(MakeRule(TEXT("*ceiling*"), {
		TEXT("UW.Taxonomy.Category.Structure.Ceiling"),
		TEXT("UW.Taxonomy.Function.Blocking")
	}, 10));

	// 15. Pillar
	RegisterRule(MakeRule(TEXT("*pillar*"), {
		TEXT("UW.Taxonomy.Category.Structure.Pillar"),
		TEXT("UW.Taxonomy.Function.Blocking")
	}, 10));

	// 16. Column (alias for pillar)
	RegisterRule(MakeRule(TEXT("*column*"), {
		TEXT("UW.Taxonomy.Category.Structure.Pillar"),
		TEXT("UW.Taxonomy.Function.Blocking")
	}, 10));

	// 17. Stairs
	RegisterRule(MakeRule(TEXT("*stair*"), {
		TEXT("UW.Taxonomy.Category.Structure.Stairs"),
		TEXT("UW.Taxonomy.Function.Blocking")
	}, 10));

	// 18. Door
	RegisterRule(MakeRule(TEXT("*door*"), {
		TEXT("UW.Taxonomy.Category.Structure.Door"),
		TEXT("UW.Taxonomy.Function.Door"),
		TEXT("UW.Taxonomy.Function.Interactable")
	}, 15));

	// 19. Window
	RegisterRule(MakeRule(TEXT("*window*"), {
		TEXT("UW.Taxonomy.Category.Structure.Window"),
		TEXT("UW.Taxonomy.Function.Decoration")
	}, 10));

	// 20. Fence
	RegisterRule(MakeRule(TEXT("*fence*"), {
		TEXT("UW.Taxonomy.Category.Structure.Fence"),
		TEXT("UW.Taxonomy.Function.Blocking")
	}, 10));

	// 21. Railing (alias for fence)
	RegisterRule(MakeRule(TEXT("*railing*"), {
		TEXT("UW.Taxonomy.Category.Structure.Fence"),
		TEXT("UW.Taxonomy.Function.Blocking")
	}, 10));

	// 22. Bridge
	RegisterRule(MakeRule(TEXT("*bridge*"), {
		TEXT("UW.Taxonomy.Category.Structure.Bridge"),
		TEXT("UW.Taxonomy.Function.Blocking")
	}, 10));

	// 23. Arch
	RegisterRule(MakeRule(TEXT("*arch*"), {
		TEXT("UW.Taxonomy.Category.Structure.Arch"),
		TEXT("UW.Taxonomy.Function.Decoration")
	}, 10));

	// 24. Roof
	RegisterRule(MakeRule(TEXT("*roof*"), {
		TEXT("UW.Taxonomy.Category.Structure.Roof"),
		TEXT("UW.Taxonomy.Function.Blocking")
	}, 10));

	// ===== Furniture =====

	// 25. Chair
	RegisterRule(MakeRule(TEXT("*chair*"), {
		TEXT("UW.Taxonomy.Category.Furniture.Chair"),
		TEXT("UW.Taxonomy.Function.Sittable")
	}, 10));

	// 26. Seat (alias for chair)
	RegisterRule(MakeRule(TEXT("*seat*"), {
		TEXT("UW.Taxonomy.Category.Furniture.Chair"),
		TEXT("UW.Taxonomy.Function.Sittable")
	}, 10));

	// 27. Table
	RegisterRule(MakeRule(TEXT("*table*"), {
		TEXT("UW.Taxonomy.Category.Furniture.Table"),
		TEXT("UW.Taxonomy.Function.Blocking")
	}, 10));

	// 28. Desk (alias for table)
	RegisterRule(MakeRule(TEXT("*desk*"), {
		TEXT("UW.Taxonomy.Category.Furniture.Table"),
		TEXT("UW.Taxonomy.Function.Blocking")
	}, 10));

	// 29. Bed
	RegisterRule(MakeRule(TEXT("*bed*"), {
		TEXT("UW.Taxonomy.Category.Furniture.Bed"),
		TEXT("UW.Taxonomy.Function.Sittable")
	}, 10));

	// 30. Shelf
	RegisterRule(MakeRule(TEXT("*shelf*"), {
		TEXT("UW.Taxonomy.Category.Furniture.Shelf"),
		TEXT("UW.Taxonomy.Function.Blocking")
	}, 10));

	// 31. Bookshelf (higher priority alias)
	RegisterRule(MakeRule(TEXT("*bookshelf*"), {
		TEXT("UW.Taxonomy.Category.Furniture.Shelf"),
		TEXT("UW.Taxonomy.Function.Blocking"),
		TEXT("UW.Taxonomy.Function.Container")
	}, 12));

	// 32. Cabinet
	RegisterRule(MakeRule(TEXT("*cabinet*"), {
		TEXT("UW.Taxonomy.Category.Furniture.Cabinet"),
		TEXT("UW.Taxonomy.Function.Container")
	}, 10));

	// 33. Wardrobe (alias for cabinet)
	RegisterRule(MakeRule(TEXT("*wardrobe*"), {
		TEXT("UW.Taxonomy.Category.Furniture.Cabinet"),
		TEXT("UW.Taxonomy.Function.Container")
	}, 10));

	// 34. Chest
	RegisterRule(MakeRule(TEXT("*chest*"), {
		TEXT("UW.Taxonomy.Category.Furniture.Chest"),
		TEXT("UW.Taxonomy.Function.Container"),
		TEXT("UW.Taxonomy.Function.Interactable")
	}, 15));

	// 35. Treasure (alias for chest)
	RegisterRule(MakeRule(TEXT("*treasure*"), {
		TEXT("UW.Taxonomy.Category.Furniture.Chest"),
		TEXT("UW.Taxonomy.Function.Container"),
		TEXT("UW.Taxonomy.Function.Interactable")
	}, 15));

	// 36. Bench
	RegisterRule(MakeRule(TEXT("*bench*"), {
		TEXT("UW.Taxonomy.Category.Furniture.Bench"),
		TEXT("UW.Taxonomy.Function.Sittable")
	}, 10));

	// ===== Props =====

	// 37. Barrel
	RegisterRule(MakeRule(TEXT("*barrel*"), {
		TEXT("UW.Taxonomy.Category.Prop.Barrel"),
		TEXT("UW.Taxonomy.Function.Destructible"),
		TEXT("UW.Taxonomy.Function.Physics")
	}, 12));

	// 38. Crate
	RegisterRule(MakeRule(TEXT("*crate*"), {
		TEXT("UW.Taxonomy.Category.Prop.Crate"),
		TEXT("UW.Taxonomy.Function.Destructible"),
		TEXT("UW.Taxonomy.Function.Physics")
	}, 12));

	// 39. Box
	RegisterRule(MakeRule(TEXT("*box*"), {
		TEXT("UW.Taxonomy.Category.Prop.Crate"),
		TEXT("UW.Taxonomy.Function.Destructible"),
		TEXT("UW.Taxonomy.Function.Physics")
	}, 12));

	// 40. Pot
	RegisterRule(MakeRule(TEXT("*pot*"), {
		TEXT("UW.Taxonomy.Category.Prop.Pot"),
		TEXT("UW.Taxonomy.Function.Destructible")
	}, 10));

	// 41. Vase (alias for pot)
	RegisterRule(MakeRule(TEXT("*vase*"), {
		TEXT("UW.Taxonomy.Category.Prop.Pot"),
		TEXT("UW.Taxonomy.Function.Destructible")
	}, 10));

	// 42. Urn (alias for pot)
	RegisterRule(MakeRule(TEXT("*urn*"), {
		TEXT("UW.Taxonomy.Category.Prop.Pot"),
		TEXT("UW.Taxonomy.Function.Destructible")
	}, 10));

	// 43. Sword
	RegisterRule(MakeRule(TEXT("*sword*"), {
		TEXT("UW.Taxonomy.Category.Prop.Weapon"),
		TEXT("UW.Taxonomy.Function.Pickup"),
		TEXT("UW.Taxonomy.Material.Metal")
	}, 12));

	// 44. Axe
	RegisterRule(MakeRule(TEXT("*axe*"), {
		TEXT("UW.Taxonomy.Category.Prop.Weapon"),
		TEXT("UW.Taxonomy.Function.Pickup"),
		TEXT("UW.Taxonomy.Material.Metal")
	}, 12));

	// 45. Hammer
	RegisterRule(MakeRule(TEXT("*hammer*"), {
		TEXT("UW.Taxonomy.Category.Prop.Weapon"),
		TEXT("UW.Taxonomy.Function.Pickup"),
		TEXT("UW.Taxonomy.Material.Metal")
	}, 12));

	// 46. Weapon (generic)
	RegisterRule(MakeRule(TEXT("*weapon*"), {
		TEXT("UW.Taxonomy.Category.Prop.Weapon"),
		TEXT("UW.Taxonomy.Function.Pickup")
	}, 12));

	// 47. Tool (generic)
	RegisterRule(MakeRule(TEXT("*tool*"), {
		TEXT("UW.Taxonomy.Category.Prop.Tool"),
		TEXT("UW.Taxonomy.Function.Pickup")
	}, 10));

	// 48. Shovel
	RegisterRule(MakeRule(TEXT("*shovel*"), {
		TEXT("UW.Taxonomy.Category.Prop.Tool"),
		TEXT("UW.Taxonomy.Function.Pickup")
	}, 10));

	// 49. Pickaxe
	RegisterRule(MakeRule(TEXT("*pickaxe*"), {
		TEXT("UW.Taxonomy.Category.Prop.Tool"),
		TEXT("UW.Taxonomy.Function.Pickup"),
		TEXT("UW.Taxonomy.Material.Metal")
	}, 10));

	// 50. Food (generic)
	RegisterRule(MakeRule(TEXT("*food*"), {
		TEXT("UW.Taxonomy.Category.Prop.Food"),
		TEXT("UW.Taxonomy.Function.Pickup")
	}, 10));

	// 51. Bread
	RegisterRule(MakeRule(TEXT("*bread*"), {
		TEXT("UW.Taxonomy.Category.Prop.Food"),
		TEXT("UW.Taxonomy.Function.Pickup")
	}, 10));

	// 52. Apple
	RegisterRule(MakeRule(TEXT("*apple*"), {
		TEXT("UW.Taxonomy.Category.Prop.Food"),
		TEXT("UW.Taxonomy.Function.Pickup")
	}, 10));

	// 53. Meat
	RegisterRule(MakeRule(TEXT("*meat*"), {
		TEXT("UW.Taxonomy.Category.Prop.Food"),
		TEXT("UW.Taxonomy.Function.Pickup")
	}, 10));

	// 54. Book
	RegisterRule(MakeRule(TEXT("*book*"), {
		TEXT("UW.Taxonomy.Category.Prop.Book"),
		TEXT("UW.Taxonomy.Function.Pickup")
	}, 10));

	// 55. Scroll
	RegisterRule(MakeRule(TEXT("*scroll*"), {
		TEXT("UW.Taxonomy.Category.Prop.Book"),
		TEXT("UW.Taxonomy.Function.Pickup")
	}, 10));

	// 56. Candle
	RegisterRule(MakeRule(TEXT("*candle*"), {
		TEXT("UW.Taxonomy.Category.Prop.Candle"),
		TEXT("UW.Taxonomy.Function.LightSource")
	}, 10));

	// 57. Sign
	RegisterRule(MakeRule(TEXT("*sign*"), {
		TEXT("UW.Taxonomy.Category.Prop.Sign"),
		TEXT("UW.Taxonomy.Function.Decoration")
	}, 8));

	// 58. Board (alias for sign)
	RegisterRule(MakeRule(TEXT("*board*"), {
		TEXT("UW.Taxonomy.Category.Prop.Sign"),
		TEXT("UW.Taxonomy.Function.Decoration")
	}, 8));

	// ===== Mechanical =====

	// 59. Lever
	RegisterRule(MakeRule(TEXT("*lever*"), {
		TEXT("UW.Taxonomy.Category.Mechanical.Lever"),
		TEXT("UW.Taxonomy.Function.Switch"),
		TEXT("UW.Taxonomy.Function.Interactable")
	}, 15));

	// 60. Button
	RegisterRule(MakeRule(TEXT("*button*"), {
		TEXT("UW.Taxonomy.Category.Mechanical.Button"),
		TEXT("UW.Taxonomy.Function.Switch"),
		TEXT("UW.Taxonomy.Function.Interactable")
	}, 15));

	// 61. Wheel
	RegisterRule(MakeRule(TEXT("*wheel*"), {
		TEXT("UW.Taxonomy.Category.Mechanical.Wheel"),
		TEXT("UW.Taxonomy.Function.Interactable")
	}, 10));

	// 62. Gear
	RegisterRule(MakeRule(TEXT("*gear*"), {
		TEXT("UW.Taxonomy.Category.Mechanical.Gear"),
		TEXT("UW.Taxonomy.Function.Decoration"),
		TEXT("UW.Taxonomy.Material.Metal")
	}, 8));

	// 63. Cog (alias for gear)
	RegisterRule(MakeRule(TEXT("*cog*"), {
		TEXT("UW.Taxonomy.Category.Mechanical.Gear"),
		TEXT("UW.Taxonomy.Function.Decoration"),
		TEXT("UW.Taxonomy.Material.Metal")
	}, 8));

	// 64. Pipe
	RegisterRule(MakeRule(TEXT("*pipe*"), {
		TEXT("UW.Taxonomy.Category.Mechanical.Pipe"),
		TEXT("UW.Taxonomy.Function.Decoration"),
		TEXT("UW.Taxonomy.Material.Metal")
	}, 8));

	// 65. Valve
	RegisterRule(MakeRule(TEXT("*valve*"), {
		TEXT("UW.Taxonomy.Category.Mechanical.Valve"),
		TEXT("UW.Taxonomy.Function.Interactable"),
		TEXT("UW.Taxonomy.Material.Metal")
	}, 10));

	// ===== Lighting =====

	// 66. Lamp
	RegisterRule(MakeRule(TEXT("*lamp*"), {
		TEXT("UW.Taxonomy.Category.Lighting.Lamp"),
		TEXT("UW.Taxonomy.Function.LightSource")
	}, 10));

	// 67. Light (generic)
	RegisterRule(MakeRule(TEXT("*light*"), {
		TEXT("UW.Taxonomy.Category.Lighting.Lamp"),
		TEXT("UW.Taxonomy.Function.LightSource")
	}, 10));

	// 68. Lantern
	RegisterRule(MakeRule(TEXT("*lantern*"), {
		TEXT("UW.Taxonomy.Category.Prop.Lantern"),
		TEXT("UW.Taxonomy.Function.LightSource")
	}, 12));

	// 69. Torch
	RegisterRule(MakeRule(TEXT("*torch*"), {
		TEXT("UW.Taxonomy.Category.Lighting.Torch"),
		TEXT("UW.Taxonomy.Function.LightSource")
	}, 12));

	// 70. Chandelier
	RegisterRule(MakeRule(TEXT("*chandelier*"), {
		TEXT("UW.Taxonomy.Category.Lighting.Chandelier"),
		TEXT("UW.Taxonomy.Function.LightSource")
	}, 12));

	// 71. Fireplace
	RegisterRule(MakeRule(TEXT("*fireplace*"), {
		TEXT("UW.Taxonomy.Category.Lighting.Fireplace"),
		TEXT("UW.Taxonomy.Function.LightSource"),
		TEXT("UW.Taxonomy.Function.Hazard")
	}, 12));

	// 72. Hearth (alias for fireplace)
	RegisterRule(MakeRule(TEXT("*hearth*"), {
		TEXT("UW.Taxonomy.Category.Lighting.Fireplace"),
		TEXT("UW.Taxonomy.Function.LightSource"),
		TEXT("UW.Taxonomy.Function.Hazard")
	}, 12));

	// 73. Campfire
	RegisterRule(MakeRule(TEXT("*campfire*"), {
		TEXT("UW.Taxonomy.Category.Lighting.Campfire"),
		TEXT("UW.Taxonomy.Function.LightSource"),
		TEXT("UW.Taxonomy.Function.Hazard")
	}, 12));

	// 74. Bonfire (alias for campfire)
	RegisterRule(MakeRule(TEXT("*bonfire*"), {
		TEXT("UW.Taxonomy.Category.Lighting.Campfire"),
		TEXT("UW.Taxonomy.Function.LightSource"),
		TEXT("UW.Taxonomy.Function.Hazard")
	}, 12));

	// ===== Vehicles =====

	// 75. Cart
	RegisterRule(MakeRule(TEXT("*cart*"), {
		TEXT("UW.Taxonomy.Category.Vehicle.Cart"),
		TEXT("UW.Taxonomy.Function.Physics"),
		TEXT("UW.Taxonomy.Material.Wood")
	}, 10));

	// 76. Boat
	RegisterRule(MakeRule(TEXT("*boat*"), {
		TEXT("UW.Taxonomy.Category.Vehicle.Boat"),
		TEXT("UW.Taxonomy.Function.Blocking"),
		TEXT("UW.Taxonomy.Material.Wood")
	}, 10));

	// 77. Ship (alias for boat)
	RegisterRule(MakeRule(TEXT("*ship*"), {
		TEXT("UW.Taxonomy.Category.Vehicle.Boat"),
		TEXT("UW.Taxonomy.Function.Blocking"),
		TEXT("UW.Taxonomy.Material.Wood")
	}, 10));

	// 78. Wagon
	RegisterRule(MakeRule(TEXT("*wagon*"), {
		TEXT("UW.Taxonomy.Category.Vehicle.Wagon"),
		TEXT("UW.Taxonomy.Function.Physics"),
		TEXT("UW.Taxonomy.Material.Wood")
	}, 10));

	// ===== Natural: Water =====

	// 79. Pond
	RegisterRule(MakeRule(TEXT("*pond*"), {
		TEXT("UW.Taxonomy.Category.Natural.Water.Pond"),
		TEXT("UW.Taxonomy.Function.Decoration")
	}, 10));

	// 80. River
	RegisterRule(MakeRule(TEXT("*river*"), {
		TEXT("UW.Taxonomy.Category.Natural.Water.River"),
		TEXT("UW.Taxonomy.Function.Hazard")
	}, 10));

	// ===== Natural: Terrain =====

	// 81. Hill
	RegisterRule(MakeRule(TEXT("*hill*"), {
		TEXT("UW.Taxonomy.Category.Natural.Terrain.Hill"),
		TEXT("UW.Taxonomy.Function.Blocking")
	}, 10));

	// ===== Additional Props =====

	// 82. Ladder → climbable
	RegisterRule(MakeRule(TEXT("*ladder*"), {
		TEXT("UW.Taxonomy.Category.Structure.Stairs"),
		TEXT("UW.Taxonomy.Function.Climbable")
	}, 12));

	// 83. Rope → climbable
	RegisterRule(MakeRule(TEXT("*rope*"), {
		TEXT("UW.Taxonomy.Category.Prop.Tool"),
		TEXT("UW.Taxonomy.Function.Climbable"),
		TEXT("UW.Taxonomy.Material.Fabric")
	}, 10));

	// 84. Platform
	RegisterRule(MakeRule(TEXT("*platform*"), {
		TEXT("UW.Taxonomy.Category.Structure.Floor"),
		TEXT("UW.Taxonomy.Function.Platform")
	}, 10));

	// 85. Shield
	RegisterRule(MakeRule(TEXT("*shield*"), {
		TEXT("UW.Taxonomy.Category.Prop.Weapon"),
		TEXT("UW.Taxonomy.Function.Pickup"),
		TEXT("UW.Taxonomy.Material.Metal")
	}, 12));

	UE_LOG(LogTemp, Log, TEXT("UWAssetTaxonomy: Loaded %d default rules"), Rules.Num());
}
