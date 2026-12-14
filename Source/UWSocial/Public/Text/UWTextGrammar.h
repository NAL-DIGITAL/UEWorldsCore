// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UWTextGrammar.generated.h"

/**
 * Helper struct for TMap<FName, TArray<FString>> since UE reflection
 * doesn't support TMap with TArray values directly in all contexts.
 */
USTRUCT(BlueprintType)
struct UWSOCIAL_API FUWStringArray
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FString> Values;
};

/**
 * UUWTextGrammar - Data asset defining a Tracery-style grammar for procedural text.
 *
 * Rules map a name to an array of possible expansions. Expansions can reference
 * other rules with #ruleName# syntax. The generator picks randomly from the
 * available expansions for each rule.
 *
 * Example grammar for NPC greetings:
 *   "origin"    → ["Hello, #title#!", "Greetings, #adjective# #title#!"]
 *   "title"     → ["traveler", "warrior", "adventurer"]
 *   "adjective" → ["brave", "weary", "mysterious"]
 *
 * Modifiers (appended with .):
 *   #ruleName.capitalize# — capitalize first letter
 *   #ruleName.upper#      — all uppercase
 *   #ruleName.s#          — simple pluralization (append 's')
 *
 * Usage: UUWTextGrammar::GenerateFrom(Grammar, "origin")
 *
 * Expansion itself belongs to UUWProceduralText in UEWorldsCore — this asset
 * is the authored data, not a second implementation of Tracery.
 */
UCLASS(BlueprintType)
class UWSOCIAL_API UUWTextGrammar : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Grammar rules. Key = rule name, Value = array of possible expansions.
	 *  Use #ruleName# in expansions to reference other rules. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Text|Grammar")
	TMap<FName, FUWStringArray> Rules;

	/**
	 * Expand this grammar starting at RuleName.
	 *
	 * Static and null-tolerant so callers do not have to guard a possibly
	 * unset asset reference: a null grammar produces an empty string.
	 *
	 * @param Grammar   Grammar to expand; null yields "".
	 * @param RuleName  Starting rule (e.g. "origin").
	 * @param Seed      Random seed for reproducible output; 0 draws a fresh one.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Text|Grammar")
	static FString GenerateFrom(const UUWTextGrammar* Grammar, FName RuleName, int32 Seed = 0);
};
