// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Math/RandomStream.h"
#include "QuestGen/UWQuestGrammarTypes.h"
#include "UWTraceryExpander.generated.h"

/**
 * UUWTraceryExpander — minimal Tracery-style grammar expander.
 *
 * Supports the subset of the Tracery syntax most useful for procedural quest
 * prose generation:
 *
 *   - `#symbol#`          — recursively expand a non-terminal
 *   - `#symbol.capitalize#` — capitalize first letter
 *   - `#symbol.a#`        — prepend "a"/"an" article (English heuristic)
 *   - `#symbol.s#`        — naive English pluralization
 *   - `#symbol.upper#`    — uppercase
 *   - `#symbol.lower#`    — lowercase
 *   - `[key:value]`       — set a per-expansion variable
 *   - `#key#`             — reads variable if no rule with that name exists
 *
 * Random selection uses FRandomStream when a seed is provided so callers can
 * reproduce a previous generation exactly. The expander caches per-symbol
 * resolutions inside a single ExpandSymbol call so repeated `#hero#` references
 * yield the same string (Tracery-style "save symbol" behavior).
 */
UCLASS(BlueprintType)
class UWPROGRESSION_API UUWTraceryExpander : public UObject
{
	GENERATED_BODY()

public:
	UUWTraceryExpander();

	/**
	 * Expand a symbol against the given grammar.
	 * @param Symbol     Non-terminal symbol to start from.
	 * @param InGrammar  Grammar containing the rules.
	 * @param MaxDepth   Recursion limit (default 10). Beyond this, expansions
	 *                   that still reference symbols are returned literally.
	 * @return Fully expanded text.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Tracery")
	FString ExpandSymbol(FName Symbol, const FUWGrammar& InGrammar, int32 MaxDepth = 10);

	/** Expand a raw string that may contain `#symbol#` references. */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Tracery")
	FString ExpandString(const FString& InText, const FUWGrammar& InGrammar, int32 MaxDepth = 10);

	/** Set the random seed for deterministic expansion. 0 = nondeterministic. */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Tracery")
	void SetRandomSeed(int32 Seed);

	/** Inject a variable that can be referenced by `#name#` in any rule. */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Tracery")
	void SetVariable(FName Name, const FString& Value);

	/** Remove all per-expansion state (variables + symbol cache). */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Tracery")
	void Reset();

	// --- Modifier helpers (also usable standalone) ---

	/** Parse a single modifier name and apply it to a string. */
	static FString ParseModifier(const FString& Modifier, const FString& Input);

	/** Capitalize first character (rest unchanged). */
	static FString Capitalize(const FString& In);

	/** Naive English pluralizer (handles y/s/x/sh/ch and "fe" -> "ves"). */
	static FString Pluralize(const FString& In);

	/** Choose "a" / "an" based on first vowel of Input. */
	static FString ArticleA(const FString& In);

private:
	/** Internal recursive expand. SymbolCache memoizes within one top-level call. */
	FString ExpandStringInternal(const FString& InText, const FUWGrammar& InGrammar, int32 Depth, int32 MaxDepth, TMap<FName, FString>& SymbolCache);

	/** Pick one element of an array using RandomStream. */
	const FString& PickExpansion(const TArray<FString>& Expansions);

	/** Parse `#symbol(.mod1.mod2)?#` content (everything between the # tokens). */
	void ParseSymbolToken(const FString& Token, FString& OutSymbol, TArray<FString>& OutModifiers);

private:
	/** Random stream used for expansion selection. */
	FRandomStream RandomStream;

	/** Per-expansion variables (set via [key:value] or SetVariable). */
	UPROPERTY()
	TMap<FName, FString> Variables;

	/** True if a deterministic seed was set. */
	bool bHasSeed = false;
};
