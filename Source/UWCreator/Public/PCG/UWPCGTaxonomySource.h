// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "PCGSettings.h"
#include "GameplayTagContainer.h"
#include "UWPCGTaxonomySource.generated.h"

class UUWContentPool;

/**
 * UWPCGTaxonomySource — PCG node that queries UW content pools by taxonomy tags.
 *
 * Filters a UUWContentPool by required/excluded tags, then outputs PCG point data
 * where each point has attributes: ClassPath (string), Tags (string), Weight (float).
 *
 * Use in PCG graphs for procedural content generation that respects the UW taxonomy:
 *   "Generate a forest" → RequiredTags: UW.Taxonomy.Nature.Tree, ContentPool: NaturePool
 *   Each output point carries the ClassPath of the selected tree actor for spawning.
 */
UCLASS(BlueprintType, ClassGroup = (Procedural))
class UWCREATOR_API UUWPCGTaxonomySourceSettings : public UPCGSettings
{
	GENERATED_BODY()

public:
	/** Content pool to query */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "UW Taxonomy")
	TSoftObjectPtr<UUWContentPool> ContentPool;

	/** Tags that entries must match (all required) */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "UW Taxonomy")
	FGameplayTagContainer RequiredTags;

	/** Tags that exclude entries */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "UW Taxonomy")
	FGameplayTagContainer ExcludeTags;

	/** Maximum number of entries to output (0 = all matching) */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "UW Taxonomy", meta = (ClampMin = "0"))
	int32 MaxEntries = 0;

	/** If true, randomly select from matching entries. If false, output all matches. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "UW Taxonomy")
	bool bRandomSelect = false;

	/** Random seed for reproducible results */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "UW Taxonomy", meta = (EditCondition = "bRandomSelect"))
	int32 RandomSeed = 42;

#if WITH_EDITOR
	virtual FName GetDefaultNodeName() const override { return FName(TEXT("UWTaxonomySource")); }
	virtual FText GetDefaultNodeTitle() const override { return NSLOCTEXT("UWPCGTaxonomy", "NodeTitle", "UW Taxonomy Source"); }
	virtual FText GetNodeTooltipText() const override { return NSLOCTEXT("UWPCGTaxonomy", "NodeTooltip", "Query UW content pools by taxonomy tags to generate PCG points"); }
	virtual EPCGSettingsType GetType() const override { return EPCGSettingsType::Spatial; }
#endif

protected:
	virtual TArray<FPCGPinProperties> OutputPinProperties() const override;
	virtual FPCGElementPtr CreateElement() const override;
};

/** PCG Element that executes the taxonomy query */
class FUWPCGTaxonomySourceElement : public IPCGElement
{
protected:
	virtual bool ExecuteInternal(FPCGContext* Context) const override;
};
