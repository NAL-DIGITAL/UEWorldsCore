// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWTextGrammarTypes.generated.h"

// =============================================================================
// Grammar rule primitives (Tracery-style)
//
// These lived in UWProgression/QuestGen/UWQuestGrammarTypes.h until 2026-09-08
// (wave D3). They moved down to UEWorldsCore because two modules needed the same
// grammar and neither could reach the other's copy: UWProgression generated
// quest prose with UWTraceryExpander, UWSocial generated dialogue text with
// UWProceduralText, and the two were separate implementations of one idea.
// A grammar is a text primitive, not a quest feature and not a social feature.
//
// UWQuestGrammarTypes.h includes this header, so existing quest code is
// unchanged. See UWLife/docs/DUPLICATES_AND_OWNERSHIP.md §4.
// =============================================================================

/**
 * Single grammar production: Symbol -> (one of) Expansions.
 *
 * A rule is selected at random (uniform) by UUWProceduralText when its Symbol
 * is referenced via `#symbol#` syntax. Each expansion string may itself contain
 * further #symbol# references, which are expanded recursively.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWGrammarRule
{
	GENERATED_BODY()

	/** Non-terminal symbol name, referenced as `#Symbol#` in expansions. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Text|Grammar")
	FName Symbol;

	/** Possible expansions for this symbol. One is selected randomly. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Text|Grammar", meta = (MultiLine = true))
	TArray<FString> Expansions;

	FUWGrammarRule() = default;
	FUWGrammarRule(FName InSymbol, const TArray<FString>& InExpansions)
		: Symbol(InSymbol), Expansions(InExpansions) {}
};

/**
 * A collection of rules forming a grammar. Expansion starts from StartSymbol.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWGrammar
{
	GENERATED_BODY()

	/** Unique identifier for this grammar (for caching / debug). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Text|Grammar")
	FName GrammarID;

	/** All production rules in this grammar. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Text|Grammar")
	TArray<FUWGrammarRule> Rules;

	/** Root symbol where expansion begins (default: "origin"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Text|Grammar")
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
