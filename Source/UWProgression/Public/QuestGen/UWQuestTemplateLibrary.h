// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "QuestGen/UWQuestGrammarTypes.h"
#include "UWQuestTemplateLibrary.generated.h"

class UUWTraceryExpander;

/**
 * Difficulty enum used when querying templates from the library. Maps onto
 * UW.Quest.Difficulty.* tags but kept here as a Blueprint-friendly enum so
 * callers don't need to include the tags header just to ask for "Hard".
 */
UENUM(BlueprintType)
enum class EUWQuestDifficulty : uint8
{
	Easy,
	Normal,
	Hard,
	Epic,
	Any UMETA(DisplayName = "Any (don't filter)")
};

/**
 * UUWQuestTemplateLibrary — UPrimaryDataAsset holding a collection of grammar
 * quest templates. Designers create instances of this asset in the content
 * browser, fill in templates, and register them with UUWQuestGenSubsystem.
 *
 * Also supports bulk-loading templates from JSON for designer iteration:
 *
 *   {
 *     "templates": [
 *       {
 *         "templateID": "HuntWolves",
 *         "motif": "Kill",
 *         "narrativeGrammar": [
 *           {"symbol":"title","expansions":["The Hunt for #enemy.s.capitalize#"]},
 *           {"symbol":"description","expansions":["Slay #count# #enemy.s# in #location#."]}
 *         ]
 *       }
 *     ]
 *   }
 */
UCLASS(BlueprintType)
class UWPROGRESSION_API UUWQuestTemplateLibrary : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** All quest templates contained in this library. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Templates")
	TArray<FUWQuestGenTemplate> Templates;

	/** PrimaryAssetType for AssetManager lookup. */
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/** Return first template matching the given motif. Returns false if none. */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Templates")
	bool GetTemplateByMotif(FName Motif, FUWQuestGenTemplate& OutTemplate) const;

	/** Return all templates matching the given motif. */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Templates")
	TArray<FUWQuestGenTemplate> GetTemplatesByMotif(FName Motif) const;

	/**
	 * Pick a random template at the requested difficulty.
	 * @param Difficulty Difficulty band, or EUWQuestDifficulty::Any to pick freely.
	 * @param Seed       Optional seed (0 = nondeterministic).
	 * @return true if a template was selected.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Templates")
	bool GetRandomTemplate(EUWQuestDifficulty Difficulty, int32 Seed, FUWQuestGenTemplate& OutTemplate) const;

	/** Append a template (no dedup; caller's responsibility). */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Templates")
	void AddTemplate(const FUWQuestGenTemplate& Template) { Templates.Add(Template); }

	/** Remove all templates with the matching ID. Returns number removed. */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Templates")
	int32 RemoveTemplate(FName TemplateID);

	/**
	 * Bulk-load templates from a JSON string. Existing templates are kept.
	 * @return true on success, false on parse error.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Templates")
	bool LoadFromJsonString(const FString& JsonString);

	/**
	 * Bulk-load templates from a JSON file on disk.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Templates")
	bool LoadFromJsonFile(const FString& FilePath);

	/** Total template count. */
	UFUNCTION(BlueprintPure, Category = "UW|Quest|Templates")
	int32 NumTemplates() const { return Templates.Num(); }

	/** Map an EUWQuestDifficulty to its gameplay tag (or invalid tag for Any). */
	static FGameplayTag DifficultyToTag(EUWQuestDifficulty Difficulty);
};
