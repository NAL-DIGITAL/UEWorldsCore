// Copyright NALWorlds Team. All Rights Reserved.

#include "Text/UWTextGrammar.h"
#include "Text/UWProceduralText.h"

FString UUWTextGrammar::GenerateFrom(const UUWTextGrammar* Grammar, FName RuleName, int32 Seed)
{
	if (!Grammar)
	{
		return FString();
	}

	// FUWStringArray exists only because UE reflection dislikes TMap<FName,
	// TArray<FString>> in a UPROPERTY; the expander takes the plain shape.
	TMap<FName, TArray<FString>> RuleMap;
	RuleMap.Reserve(Grammar->Rules.Num());
	for (const TPair<FName, FUWStringArray>& Pair : Grammar->Rules)
	{
		RuleMap.Add(Pair.Key, Pair.Value.Values);
	}

	return UUWProceduralText::GenerateFromRules(RuleMap, RuleName, Seed);
}
