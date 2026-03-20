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
 * Usage: UUWProceduralText::Generate(Grammar, "origin")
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
};
