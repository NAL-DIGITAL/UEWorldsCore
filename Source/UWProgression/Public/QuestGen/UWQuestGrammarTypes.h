// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Quest/UWQuestTypes.h"
#include "UWQuestGrammarTypes.generated.h"

class AActor;

// =============================================================================
// Grammar rule primitives (Tracery-style)
// =============================================================================

/**
 * Single grammar production: Symbol -> (one of) Expansions.
 *
 * A rule is selected at random (uniform) by UWTraceryExpander when its
 * Symbol is referenced via `#symbol#` syntax. Each expansion string may
 * itself contain further #symbol# references which are expanded recursively.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWGrammarRule
{
	GENERATED_BODY()

	/** Non-terminal symbol name, referenced as `#Symbol#` in expansions. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Grammar")
	FName Symbol;

	/** Possible expansions for this symbol. One is selected randomly. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Grammar", meta = (MultiLine = true))
	TArray<FString> Expansions;

	FUWGrammarRule() = default;
	FUWGrammarRule(FName InSymbol, const TArray<FString>& InExpansions)
		: Symbol(InSymbol), Expansions(InExpansions) {}
};

/**
 * A collection of rules forming a grammar. Expansion starts from StartSymbol.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWGrammar
{
	GENERATED_BODY()

	/** Unique identifier for this grammar (for caching / debug). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Grammar")
	FName GrammarID;

	/** All production rules in this grammar. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Grammar")
	TArray<FUWGrammarRule> Rules;

	/** Root symbol where expansion begins (default: "origin"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Grammar")
	FString StartSymbol = TEXT("origin");

	/** Lookup helper: find a rule by symbol. Returns nullptr if not found. */
	const FUWGrammarRule* FindRule(FName InSymbol) const
	{
		for (const FUWGrammarRule& R : Rules)
		{
			if (R.Symbol == InSymbol)
			{
				return &R;
			}
		}
		return nullptr;
	}

	bool IsValid() const { return Rules.Num() > 0 && !StartSymbol.IsEmpty(); }
};

// =============================================================================
// Quest template (structural skeleton + narrative grammar)
// =============================================================================

/**
 * Structural quest template combining a motif (Kill/Gather/Deliver/...) with
 * a narrative grammar used to generate prose Title/Description.
 *
 * Templates can be authored as UPrimaryDataAsset entries (see
 * UUWQuestTemplateLibrary) or baked in C++ as fallbacks in
 * UUWQuestGenSubsystem::BuildDefaultTemplates().
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWQuestGenTemplate
{
	GENERATED_BODY()

	/** Stable identifier for this template (used for tracking, save/load). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	FName TemplateID;

	/**
	 * Motif tag identifier (e.g. "Kill", "Gather", "Deliver", "Escort",
	 * "Defend", "Investigate", "Explore"). The matching UW.Quest.Motif.* tag
	 * is also stored in MotifTag for fast tag-based filtering.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	FName Motif;

	/** Cached motif gameplay tag (optional, mirrors Motif). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	FGameplayTag MotifTag;

	/** Difficulty band tag (UW.Quest.Difficulty.Easy/Normal/Hard/Epic). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	FGameplayTag DifficultyTag;

	/**
	 * Entity slots this template requires (e.g. "enemy.type", "item.material",
	 * "npc.name", "location"). The context provider fills these with concrete
	 * tokens from FUWQuestGenerationContext.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	TArray<FName> RequiredEntities;

	/** Narrative grammar rules used to generate Title and Description. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	TArray<FUWGrammarRule> NarrativeGrammar;

	/** Symbol to expand for the quest title (default: "title"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	FString TitleSymbol = TEXT("title");

	/** Symbol to expand for the quest description (default: "description"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	FString DescriptionSymbol = TEXT("description");

	/** Min objective count (e.g. kill 3..7 enemies). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template", meta = (ClampMin = "1"))
	int32 MinObjectiveCount = 3;

	/** Max objective count. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template", meta = (ClampMin = "1"))
	int32 MaxObjectiveCount = 7;

	/** Base XP awarded at Normal difficulty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template", meta = (ClampMin = "0"))
	int32 BaseXP = 100;

	/** Base currency reward at Normal difficulty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template", meta = (ClampMin = "0"))
	int32 BaseCurrency = 50;

	bool IsValid() const { return !TemplateID.IsNone() && !Motif.IsNone(); }
};

// =============================================================================
// Generated runtime quest
// =============================================================================

/**
 * The product of UUWQuestGenSubsystem::GenerateQuest — a fully resolved quest
 * containing rendered prose and concrete objectives compatible with the
 * existing FUWQuestObjective / UUWQuest pipeline.
 *
 * NOTE: distinct from FUWGeneratedQuest in UWQuestGeneratorTypes.h. That older
 * struct is template-based; this one is grammar-based.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWGenQuest
{
	GENERATED_BODY()

	/** Unique quest identifier (deterministic from seed when one is provided). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	FName QuestID;

	/** Template this quest was generated from. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	FName TemplateID;

	/** Motif (Kill/Gather/etc.) of the source template. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	FName Motif;

	/** Rendered title (e.g. "The Hunt for the Wolves"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	FString Title;

	/** Rendered description (multi-line allowed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated", meta = (MultiLine = true))
	FString Description;

	/** Concrete objectives compatible with existing UUWQuestComponent runtime. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	TArray<FUWQuestObjective> Objectives;

	/** Difficulty band this quest was generated at. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	FGameplayTag DifficultyTag;

	/** XP awarded on completion (already scaled by difficulty). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	int32 XPReward = 0;

	/** Currency awarded on completion (already scaled by difficulty). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	int32 CurrencyReward = 0;

	/** Random seed used during generation (for replay/sync). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	int32 RandomSeed = 0;

	bool IsValid() const { return !QuestID.IsNone() && Objectives.Num() > 0; }
};

// =============================================================================
// Generation context (knobs passed by callers)
// =============================================================================

/**
 * Context for a single GenerateQuest call. Provides world-grounding so the
 * generator can pick believable enemy types, item materials, NPC names, and
 * locations relevant to the current play space.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWQuestGenerationContext
{
	GENERATED_BODY()

	/** Region / biome name used to flavor description text. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generation")
	FName WorldRegion;

	/** Candidate NPCs that may appear in escort/deliver/investigate quests. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generation")
	TArray<TObjectPtr<AActor>> AvailableNPCs;

	/** Candidate item tags for gather/deliver quests. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generation")
	TArray<FName> AvailableItems;

	/** Candidate enemy class tags for kill/defend quests. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generation")
	TArray<FName> AvailableEnemyTypes;

	/** Candidate location names for deliver/escort/investigate quests. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generation")
	TArray<FName> AvailableLocations;

	/** Player level (drives difficulty selection if no difficulty was forced). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generation", meta = (ClampMin = "0"))
	int32 PlayerLevel = 1;

	/**
	 * Deterministic seed for the entire generation. 0 = use nondeterministic.
	 * Same seed + same template + same context produces the same FUWGenQuest.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generation")
	int32 RandomSeed = 0;

	/** Optional forced difficulty (if invalid, picked from player level). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generation")
	FGameplayTag ForcedDifficulty;
};
