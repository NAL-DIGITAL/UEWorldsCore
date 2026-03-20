// Copyright NALWorlds Team. All Rights Reserved.

#include "Text/UWProceduralText.h"
#include "Text/UWTextGrammar.h"

FString UUWProceduralText::Generate(const UUWTextGrammar* Grammar, FName RuleName, int32 Seed)
{
	if (!Grammar)
	{
		return FString();
	}

	// Convert FUWStringArray map to plain TArray<FString> map
	TMap<FName, TArray<FString>> RuleMap;
	for (const auto& Pair : Grammar->Rules)
	{
		RuleMap.Add(Pair.Key, Pair.Value.Values);
	}

	return GenerateFromRules(RuleMap, RuleName, Seed);
}

FString UUWProceduralText::GenerateFromRules(const TMap<FName, TArray<FString>>& Rules, FName RuleName, int32 Seed)
{
	const TArray<FString>* Expansions = Rules.Find(RuleName);
	if (!Expansions || Expansions->Num() == 0)
	{
		return FString();
	}

	FRandomStream Rng(Seed != 0 ? Seed : FMath::Rand());
	const int32 Index = Rng.RandRange(0, Expansions->Num() - 1);

	return ExpandString(Rules, (*Expansions)[Index], Rng, 0);
}

FString UUWProceduralText::ExpandString(const TMap<FName, TArray<FString>>& Rules,
	const FString& Input, FRandomStream& Rng, int32 Depth)
{
	if (Depth >= MaxExpansionDepth)
	{
		return Input;
	}

	FString Result;
	Result.Reserve(Input.Len() * 2);

	int32 i = 0;
	while (i < Input.Len())
	{
		if (Input[i] == '#')
		{
			// Find the closing #
			const int32 End = Input.Find(TEXT("#"), ESearchCase::CaseSensitive, ESearchDir::FromStart, i + 1);
			if (End == INDEX_NONE)
			{
				// No closing # — output rest as literal
				Result.Append(*Input + i, Input.Len() - i);
				break;
			}

			// Extract token between # marks
			FString Token = Input.Mid(i + 1, End - i - 1);

			// Check for modifiers: #ruleName.modifier#
			FString RuleName;
			FString Modifier;
			if (Token.Split(TEXT("."), &RuleName, &Modifier))
			{
				// Has modifier
			}
			else
			{
				RuleName = Token;
			}

			// Look up the rule and expand
			const TArray<FString>* Expansions = Rules.Find(FName(*RuleName));
			if (Expansions && Expansions->Num() > 0)
			{
				const int32 Index = Rng.RandRange(0, Expansions->Num() - 1);
				FString Expanded = ExpandString(Rules, (*Expansions)[Index], Rng, Depth + 1);

				if (!Modifier.IsEmpty())
				{
					Expanded = ApplyModifier(Expanded, Modifier);
				}

				Result.Append(Expanded);
			}
			// If rule not found, output nothing (silent skip)

			i = End + 1;
		}
		else
		{
			Result.AppendChar(Input[i]);
			i++;
		}
	}

	return Result;
}

FString UUWProceduralText::ApplyModifier(const FString& Input, const FString& Modifier)
{
	if (Input.IsEmpty())
	{
		return Input;
	}

	if (Modifier == TEXT("capitalize"))
	{
		FString Out = Input;
		Out[0] = FChar::ToUpper(Out[0]);
		return Out;
	}

	if (Modifier == TEXT("upper"))
	{
		return Input.ToUpper();
	}

	if (Modifier == TEXT("lower"))
	{
		return Input.ToLower();
	}

	if (Modifier == TEXT("s"))
	{
		// Simple English pluralization
		if (Input.EndsWith(TEXT("s")) || Input.EndsWith(TEXT("x")) ||
			Input.EndsWith(TEXT("z")) || Input.EndsWith(TEXT("ch")) ||
			Input.EndsWith(TEXT("sh")))
		{
			return Input + TEXT("es");
		}
		if (Input.EndsWith(TEXT("y")) && Input.Len() > 1)
		{
			const TCHAR BeforeY = Input[Input.Len() - 2];
			if (BeforeY != 'a' && BeforeY != 'e' && BeforeY != 'i' && BeforeY != 'o' && BeforeY != 'u')
			{
				return Input.Left(Input.Len() - 1) + TEXT("ies");
			}
		}
		return Input + TEXT("s");
	}

	if (Modifier == TEXT("a"))
	{
		// Simple a/an
		if (Input.Len() > 0)
		{
			const TCHAR First = FChar::ToLower(Input[0]);
			if (First == 'a' || First == 'e' || First == 'i' || First == 'o' || First == 'u')
			{
				return TEXT("an ") + Input;
			}
		}
		return TEXT("a ") + Input;
	}

	return Input;
}
