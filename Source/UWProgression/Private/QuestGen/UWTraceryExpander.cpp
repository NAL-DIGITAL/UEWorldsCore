// Copyright NALWorlds Team. All Rights Reserved.

#include "QuestGen/UWTraceryExpander.h"

UUWTraceryExpander::UUWTraceryExpander()
{
	// Default to a non-deterministic seed unless caller calls SetRandomSeed.
	RandomStream.Initialize(FMath::Rand());
	bHasSeed = false;
}

void UUWTraceryExpander::SetRandomSeed(int32 Seed)
{
	if (Seed == 0)
	{
		RandomStream.Initialize(FMath::Rand());
		bHasSeed = false;
	}
	else
	{
		RandomStream.Initialize(Seed);
		bHasSeed = true;
	}
}

void UUWTraceryExpander::SetVariable(FName Name, const FString& Value)
{
	Variables.Add(Name, Value);
}

void UUWTraceryExpander::Reset()
{
	Variables.Reset();
	if (bHasSeed)
	{
		RandomStream.Reset();
	}
	else
	{
		RandomStream.Initialize(FMath::Rand());
	}
}

const FString& UUWTraceryExpander::PickExpansion(const TArray<FString>& Expansions)
{
	check(Expansions.Num() > 0);
	const int32 Index = RandomStream.RandRange(0, Expansions.Num() - 1);
	return Expansions[Index];
}

void UUWTraceryExpander::ParseSymbolToken(const FString& Token, FString& OutSymbol, TArray<FString>& OutModifiers)
{
	OutSymbol.Reset();
	OutModifiers.Reset();

	TArray<FString> Parts;
	Token.ParseIntoArray(Parts, TEXT("."), /*bCullEmpty=*/ true);
	if (Parts.Num() > 0)
	{
		OutSymbol = Parts[0];
		for (int32 i = 1; i < Parts.Num(); ++i)
		{
			OutModifiers.Add(Parts[i]);
		}
	}
}

FString UUWTraceryExpander::Capitalize(const FString& In)
{
	if (In.IsEmpty())
	{
		return In;
	}
	FString Out = In;
	Out[0] = FChar::ToUpper(Out[0]);
	return Out;
}

FString UUWTraceryExpander::Pluralize(const FString& In)
{
	if (In.IsEmpty())
	{
		return In;
	}

	const FString Lower = In.ToLower();

	auto EndsWith = [&Lower](const TCHAR* Suffix) -> bool
	{
		return Lower.EndsWith(Suffix, ESearchCase::CaseSensitive);
	};

	// "wolf" -> "wolves", "knife" -> "knives"
	if (EndsWith(TEXT("fe")))
	{
		return In.LeftChop(2) + TEXT("ves");
	}
	if (Lower.Len() > 1 && Lower.EndsWith(TEXT("f")))
	{
		return In.LeftChop(1) + TEXT("ves");
	}
	// "city" -> "cities" (consonant + y)
	if (Lower.Len() > 1 && Lower.EndsWith(TEXT("y")))
	{
		const TCHAR Prev = Lower[Lower.Len() - 2];
		const bool bIsVowel = Prev == 'a' || Prev == 'e' || Prev == 'i' || Prev == 'o' || Prev == 'u';
		if (!bIsVowel)
		{
			return In.LeftChop(1) + TEXT("ies");
		}
	}
	// "box" -> "boxes", "bush" -> "bushes", "church" -> "churches", "kiss" -> "kisses"
	if (EndsWith(TEXT("s")) || EndsWith(TEXT("x")) || EndsWith(TEXT("z"))
		|| EndsWith(TEXT("sh")) || EndsWith(TEXT("ch")))
	{
		return In + TEXT("es");
	}
	return In + TEXT("s");
}

FString UUWTraceryExpander::ArticleA(const FString& In)
{
	if (In.IsEmpty())
	{
		return TEXT("a ") + In;
	}
	const TCHAR First = FChar::ToLower(In[0]);
	const bool bIsVowel = First == 'a' || First == 'e' || First == 'i' || First == 'o' || First == 'u';
	return (bIsVowel ? TEXT("an ") : TEXT("a ")) + In;
}

FString UUWTraceryExpander::ParseModifier(const FString& Modifier, const FString& Input)
{
	if (Modifier.Equals(TEXT("capitalize"), ESearchCase::IgnoreCase)
		|| Modifier.Equals(TEXT("cap"), ESearchCase::IgnoreCase))
	{
		return Capitalize(Input);
	}
	if (Modifier.Equals(TEXT("a"), ESearchCase::IgnoreCase))
	{
		return ArticleA(Input);
	}
	if (Modifier.Equals(TEXT("s"), ESearchCase::IgnoreCase)
		|| Modifier.Equals(TEXT("plural"), ESearchCase::IgnoreCase))
	{
		return Pluralize(Input);
	}
	if (Modifier.Equals(TEXT("upper"), ESearchCase::IgnoreCase)
		|| Modifier.Equals(TEXT("uppercase"), ESearchCase::IgnoreCase))
	{
		return Input.ToUpper();
	}
	if (Modifier.Equals(TEXT("lower"), ESearchCase::IgnoreCase)
		|| Modifier.Equals(TEXT("lowercase"), ESearchCase::IgnoreCase))
	{
		return Input.ToLower();
	}
	// Unknown modifier — pass through unchanged.
	return Input;
}

FString UUWTraceryExpander::ExpandSymbol(FName Symbol, const FUWGrammar& InGrammar, int32 MaxDepth)
{
	TMap<FName, FString> Cache;

	if (Symbol.IsNone())
	{
		return FString();
	}

	// Check variables first (allow simple symbol-lookup via SetVariable).
	if (const FString* Var = Variables.Find(Symbol))
	{
		return ExpandStringInternal(*Var, InGrammar, 0, MaxDepth, Cache);
	}

	const FUWGrammarRule* Rule = InGrammar.FindRule(Symbol);
	if (!Rule || Rule->Expansions.Num() == 0)
	{
		// No rule: return the symbol name literally for debug visibility.
		return Symbol.ToString();
	}
	const FString& Chosen = PickExpansion(Rule->Expansions);
	return ExpandStringInternal(Chosen, InGrammar, 0, MaxDepth, Cache);
}

FString UUWTraceryExpander::ExpandString(const FString& InText, const FUWGrammar& InGrammar, int32 MaxDepth)
{
	TMap<FName, FString> Cache;
	return ExpandStringInternal(InText, InGrammar, 0, MaxDepth, Cache);
}

FString UUWTraceryExpander::ExpandStringInternal(const FString& InText, const FUWGrammar& InGrammar, int32 Depth, int32 MaxDepth, TMap<FName, FString>& SymbolCache)
{
	if (Depth >= MaxDepth)
	{
		// Recursion guard: return the unexpanded text literally.
		return InText;
	}

	FString Out;
	Out.Reserve(InText.Len());

	int32 i = 0;
	const int32 Len = InText.Len();

	while (i < Len)
	{
		const TCHAR C = InText[i];

		if (C == TEXT('\\') && i + 1 < Len)
		{
			// Escaped character: take the next character literally.
			Out.AppendChar(InText[i + 1]);
			i += 2;
			continue;
		}

		if (C == TEXT('['))
		{
			// In-line variable assignment: [key:value]
			const int32 End = InText.Find(TEXT("]"), ESearchCase::CaseSensitive, ESearchDir::FromStart, i + 1);
			if (End == INDEX_NONE)
			{
				Out.AppendChar(C);
				++i;
				continue;
			}
			const FString Inner = InText.Mid(i + 1, End - i - 1);
			int32 Colon = INDEX_NONE;
			if (Inner.FindChar(TEXT(':'), Colon) && Colon > 0)
			{
				const FString Key = Inner.Left(Colon).TrimStartAndEnd();
				const FString Value = Inner.Mid(Colon + 1).TrimStartAndEnd();
				// Expand the value first.
				const FString ExpandedValue = ExpandStringInternal(Value, InGrammar, Depth + 1, MaxDepth, SymbolCache);
				Variables.Add(FName(*Key), ExpandedValue);
			}
			i = End + 1;
			continue;
		}

		if (C == TEXT('#'))
		{
			const int32 End = InText.Find(TEXT("#"), ESearchCase::CaseSensitive, ESearchDir::FromStart, i + 1);
			if (End == INDEX_NONE)
			{
				// Unmatched #: emit literally.
				Out.AppendChar(C);
				++i;
				continue;
			}
			const FString Token = InText.Mid(i + 1, End - i - 1);
			FString SymbolStr;
			TArray<FString> Modifiers;
			ParseSymbolToken(Token, SymbolStr, Modifiers);

			FString Resolved;
			if (!SymbolStr.IsEmpty())
			{
				const FName SymbolName(*SymbolStr);

				// Cache memoizes per top-level expansion so #hero# is consistent.
				if (const FString* Cached = SymbolCache.Find(SymbolName))
				{
					Resolved = *Cached;
				}
				else if (const FString* Var = Variables.Find(SymbolName))
				{
					Resolved = ExpandStringInternal(*Var, InGrammar, Depth + 1, MaxDepth, SymbolCache);
					SymbolCache.Add(SymbolName, Resolved);
				}
				else if (const FUWGrammarRule* Rule = InGrammar.FindRule(SymbolName))
				{
					if (Rule->Expansions.Num() > 0)
					{
						const FString& Picked = PickExpansion(Rule->Expansions);
						Resolved = ExpandStringInternal(Picked, InGrammar, Depth + 1, MaxDepth, SymbolCache);
						SymbolCache.Add(SymbolName, Resolved);
					}
					else
					{
						Resolved = SymbolStr;
					}
				}
				else
				{
					// Unknown symbol — keep as-is for debug visibility.
					Resolved = SymbolStr;
				}

				// Apply modifiers in left-to-right order.
				for (const FString& Mod : Modifiers)
				{
					Resolved = ParseModifier(Mod, Resolved);
				}
			}

			Out.Append(Resolved);
			i = End + 1;
			continue;
		}

		Out.AppendChar(C);
		++i;
	}

	return Out;
}
