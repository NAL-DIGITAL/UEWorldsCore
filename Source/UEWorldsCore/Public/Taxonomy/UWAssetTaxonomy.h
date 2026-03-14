// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Taxonomy/UWTaxonomyTypes.h"
#include "Engine/DataTable.h"
#include "UWAssetTaxonomy.generated.h"

/**
 * Taxonomy database subsystem.
 * Stores classification rules and tag-to-property mappings.
 * Loaded from DataTables + INI config + runtime registration.
 */
UCLASS()
class UEWORLDSCORE_API UUWAssetTaxonomy : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// ===== Rule Management =====

	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy")
	void RegisterRule(const FUWTaxonomyRule& Rule);

	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy")
	void LoadRulesFromDataTable(UDataTable* DataTable);

	UFUNCTION(BlueprintPure, Category = "UW Taxonomy")
	const TArray<FUWTaxonomyRule>& GetAllRules() const { return Rules; }

	UFUNCTION(BlueprintPure, Category = "UW Taxonomy")
	int32 GetRuleCount() const { return Rules.Num(); }

	// ===== Property Mappings =====

	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy")
	void RegisterTagMapping(const FUWTagPropertyMapping& Mapping);

	const FUWTagPropertyMapping* FindMappingForTag(FGameplayTag Tag) const;

	UFUNCTION(BlueprintPure, Category = "UW Taxonomy")
	const TArray<FUWTagPropertyMapping>& GetTagPropertyMappings() const { return TagMappings; }

	// ===== Classification =====

	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy")
	FUWClassificationResult ClassifyMesh(UStaticMesh* Mesh) const;

	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy")
	FUWClassificationResult ClassifyByName(const FString& MeshName) const;

	FUWClassificationResult ClassifyFull(const FString& MeshName, const FBox& BoundingBox,
		const TArray<FString>& MaterialNames) const;

	// ===== Utility =====

	UFUNCTION(BlueprintPure, Category = "UW Taxonomy")
	static TArray<FString> TokenizeMeshName(const FString& MeshName);

	UFUNCTION(BlueprintPure, Category = "UW Taxonomy")
	static FGameplayTag ClassifySize(const FBox& BoundingBox);

private:
	TArray<FUWTaxonomyRule> Rules;
	TArray<FUWTagPropertyMapping> TagMappings;
	TMap<FString, TArray<int32>> KeywordIndex;

	void LoadDefaultRules();
	void RebuildIndex();

	bool MatchesRule(const FString& MeshName, const TArray<FString>& Tokens,
		const FUWTaxonomyRule& Rule, const FBox* BoundingBox = nullptr) const;

	FSoftClassPath ResolveWrapperClass(const FGameplayTagContainer& Tags) const;
};
