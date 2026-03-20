// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "UWProceduralText.generated.h"

class UUWTextGrammar;

/**
 * UUWProceduralText - Tracery-style procedural text generator.
 *
 * Expands grammar rules by recursively replacing #ruleName# tokens
 * with random selections from the grammar's rule arrays.
 */
UCLASS()
class UWSOCIAL_API UUWProceduralText : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Generate text from a grammar data asset, starting at the given rule.
	 *  @param Grammar  The grammar to expand.
	 *  @param RuleName The starting rule (e.g., "origin").
	 *  @param Seed     Random seed for reproducible output (0 = non-deterministic).
	 *  @return The expanded text string. */
	UFUNCTION(BlueprintCallable, Category = "UW Text")
	static FString Generate(const UUWTextGrammar* Grammar, FName RuleName, int32 Seed = 0);

	/** Generate text with a raw rule map (no DataAsset needed).
	 *  @param Rules    Map of rule name → expansion arrays.
	 *  @param RuleName The starting rule.
	 *  @param Seed     Random seed (0 = non-deterministic).
	 *  @return The expanded text string. */
	static FString GenerateFromRules(const TMap<FName, TArray<FString>>& Rules, FName RuleName, int32 Seed = 0);

private:
	/** Recursively expand a string, replacing #token# references. */
	static FString ExpandString(const TMap<FName, TArray<FString>>& Rules, const FString& Input,
		FRandomStream& Rng, int32 Depth);

	/** Apply a modifier to a string (capitalize, upper, s). */
	static FString ApplyModifier(const FString& Input, const FString& Modifier);

	/** Max recursion depth to prevent infinite loops */
	static constexpr int32 MaxExpansionDepth = 32;
};
