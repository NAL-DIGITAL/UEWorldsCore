// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Math/RandomStream.h"
#include "Text/UWTextGrammarTypes.h"
#include "UWProceduralText.generated.h"

/**
 * UUWProceduralText — the plugin's single Tracery-style grammar expander.
 *
 * Merged 2026-09-08 (wave D3) from two implementations that had grown apart:
 *   - UWProgression/QuestGen/UWTraceryExpander — stateful, variables, symbol
 *     cache, the richer modifier set; the one quest generation actually used.
 *   - UWSocial/Text/UWProceduralText — a static library with a weaker expander
 *     and no production consumer at all.
 * Neither module could reach the other, so the duplicate was structural. The
 * survivor lives in UEWorldsCore, which both can see, and carries the union of
 * the two behaviours plus the cycle handling that the older tests demanded and
 * never got. See UWLife/docs/DUPLICATES_AND_OWNERSHIP.md §4.
 *
 * Syntax:
 *   - `#symbol#`            — recursively expand a non-terminal
 *   - `#symbol.capitalize#` — capitalize the first letter (alias: `.cap`)
 *   - `#symbol.a#`          — prepend "a"/"an" (English heuristic)
 *   - `#symbol.s#`          — English pluralization (alias: `.plural`)
 *   - `#symbol.upper#` / `#symbol.lower#`
 *   - `[key:value]`         — assign a per-expansion variable; `value` is
 *                             expanded first, and nested brackets are matched
 *   - `[key]`               — a bracket block with no colon is dropped
 *   - `#key#`               — reads a variable when no rule carries that name
 *
 * Termination: a symbol that is already being expanded higher in the stack is
 * emitted as its own name instead of recursing, so `a -> #a#` yields "a" and
 * `a -> #b# -> #a#` terminates. A depth limit is the second line of defence,
 * not the first. Unmatched `#` or `[` are emitted literally.
 *
 * Determinism: with SetRandomSeed, the same (seed, grammar, variables) triple
 * always produces the same text. Within one top-level expansion a symbol
 * resolves once and is reused, so `#hero#` twice names the same hero.
 */
UCLASS(BlueprintType)
class UEWORLDSCORE_API UUWProceduralText : public UObject
{
	GENERATED_BODY()

public:
	UUWProceduralText();

	// ========== Stateful expansion ==========

	/**
	 * Expand a symbol against the given grammar.
	 * @param Symbol     Non-terminal symbol to start from.
	 * @param InGrammar  Grammar containing the rules.
	 * @param MaxDepth   Recursion limit. Cycles are caught before this.
	 * @return Fully expanded text; the symbol's own name if it resolves to nothing.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Text")
	FString ExpandSymbol(FName Symbol, const FUWGrammar& InGrammar, int32 MaxDepth = 10);

	/** Expand a raw string that may contain `#symbol#` references. */
	UFUNCTION(BlueprintCallable, Category = "UW|Text")
	FString ExpandString(const FString& InText, const FUWGrammar& InGrammar, int32 MaxDepth = 10);

	/** Set the random seed for deterministic expansion. 0 = nondeterministic. */
	UFUNCTION(BlueprintCallable, Category = "UW|Text")
	void SetRandomSeed(int32 Seed);

	/** Inject a variable that can be referenced by `#name#` in any rule. */
	UFUNCTION(BlueprintCallable, Category = "UW|Text")
	void SetVariable(FName Name, const FString& Value);

	/** Remove all per-expansion state (variables + symbol cache). */
	UFUNCTION(BlueprintCallable, Category = "UW|Text")
	void Reset();

	// ========== Stateless convenience ==========

	/**
	 * One-shot expansion from a plain rule map. Returns an empty string when
	 * RuleName names no rule — a caller asking for a rule that is not there is
	 * asking for nothing, not for the rule's name.
	 *
	 * @param Rules     Map of symbol -> possible expansions.
	 * @param RuleName  Symbol to start from.
	 * @param Seed      Random seed; 0 draws a fresh one.
	 */
	static FString GenerateFromRules(const TMap<FName, TArray<FString>>& Rules, FName RuleName, int32 Seed = 0);

	// ========== Modifiers (usable standalone) ==========

	/** Parse a single modifier name and apply it to a string. */
	static FString ParseModifier(const FString& Modifier, const FString& Input);

	/** Capitalize the first character (rest unchanged). */
	static FString Capitalize(const FString& In);

	/** English pluralizer: handles y/s/x/z/sh/ch and f/fe -> ves. */
	static FString Pluralize(const FString& In);

	/** Choose "a" / "an" based on the first letter of Input. */
	static FString ArticleA(const FString& In);

private:
	/**
	 * Internal recursive expand.
	 * @param SymbolCache    Memoizes resolutions within one top-level call.
	 * @param ActiveSymbols  Symbols currently on the expansion stack; this is
	 *                       what makes cycles terminate with a name instead of
	 *                       running to MaxDepth.
	 */
	FString ExpandStringInternal(const FString& InText, const FUWGrammar& InGrammar,
		int32 Depth, int32 MaxDepth,
		TMap<FName, FString>& SymbolCache, TSet<FName>& ActiveSymbols);

	/** Resolve one `#symbol(.mod)*#` token. */
	FString ResolveSymbol(FName Symbol, const FUWGrammar& InGrammar,
		int32 Depth, int32 MaxDepth,
		TMap<FName, FString>& SymbolCache, TSet<FName>& ActiveSymbols);

	/** Pick one element of an array using RandomStream. */
	const FString& PickExpansion(const TArray<FString>& Expansions);

	/** Split `symbol.mod1.mod2` into its parts. */
	static void ParseSymbolToken(const FString& Token, FString& OutSymbol, TArray<FString>& OutModifiers);

	/**
	 * Index of the `]` matching the `[` at OpenIdx, honouring nesting.
	 * INDEX_NONE when the bracket is never closed.
	 */
	static int32 FindMatchingBracket(const FString& In, int32 OpenIdx);

private:
	/** Random stream used for expansion selection. */
	FRandomStream RandomStream;

	/** Per-expansion variables (set via [key:value] or SetVariable). */
	UPROPERTY()
	TMap<FName, FString> Variables;

	/** True if a deterministic seed was set. */
	bool bHasSeed = false;
};
