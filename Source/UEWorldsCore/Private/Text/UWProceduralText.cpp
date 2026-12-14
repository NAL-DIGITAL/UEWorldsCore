// Copyright NALWorlds Team. All Rights Reserved.

#include "Text/UWProceduralText.h"

UUWProceduralText::UUWProceduralText()
{
	RandomStream.Initialize(0);
}

// =============================================================================
// Modifiers
// =============================================================================

FString UUWProceduralText::Capitalize(const FString& In)
{
	if (In.IsEmpty())
	{
		return In;
	}
	FString Out = In;
	Out[0] = FChar::ToUpper(Out[0]);
	return Out;
}

FString UUWProceduralText::Pluralize(const FString& In)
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

	// "knife" -> "knives", "wolf" -> "wolves"
	if (EndsWith(TEXT("fe")))
	{
		return In.LeftChop(2) + TEXT("ves");
	}
	if (Lower.Len() > 1 && EndsWith(TEXT("f")))
	{
		return In.LeftChop(1) + TEXT("ves");
	}
	// "city" -> "cities" (consonant + y), but "day" -> "days"
	if (Lower.Len() > 1 && EndsWith(TEXT("y")))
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

FString UUWProceduralText::ArticleA(const FString& In)
{
	if (In.IsEmpty())
	{
		return TEXT("a ") + In;
	}
	const TCHAR First = FChar::ToLower(In[0]);
	const bool bIsVowel = First == 'a' || First == 'e' || First == 'i' || First == 'o' || First == 'u';
	return (bIsVowel ? TEXT("an ") : TEXT("a ")) + In;
}

FString UUWProceduralText::ParseModifier(const FString& Modifier, const FString& Input)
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
	// Unknown modifier — pass through unchanged rather than lose the text.
	return Input;
}

// =============================================================================
// State
// =============================================================================

void UUWProceduralText::SetRandomSeed(int32 Seed)
{
	RandomStream.Initialize(Seed);
	bHasSeed = true;
}

void UUWProceduralText::SetVariable(FName Name, const FString& Value)
{
	if (!Name.IsNone())
	{
		Variables.Add(Name, Value);
	}
}

void UUWProceduralText::Reset()
{
	Variables.Reset();
}

const FString& UUWProceduralText::PickExpansion(const TArray<FString>& Expansions)
{
	static const FString Empty;
	if (Expansions.Num() == 0)
	{
		return Empty;
	}
	if (Expansions.Num() == 1)
	{
		return Expansions[0];
	}
	const int32 Index = bHasSeed
		? RandomStream.RandRange(0, Expansions.Num() - 1)
		: FMath::RandRange(0, Expansions.Num() - 1);
	return Expansions[Index];
}

// =============================================================================
// Parsing helpers
// =============================================================================

void UUWProceduralText::ParseSymbolToken(const FString& Token, FString& OutSymbol, TArray<FString>& OutModifiers)
{
	OutModifiers.Reset();
	Token.ParseIntoArray(OutModifiers, TEXT("."), /*CullEmpty=*/ true);
	if (OutModifiers.Num() == 0)
	{
		OutSymbol = Token;
		return;
	}
	OutSymbol = OutModifiers[0];
	OutModifiers.RemoveAt(0);
}

int32 UUWProceduralText::FindMatchingBracket(const FString& In, int32 OpenIdx)
{
	int32 Depth = 0;
	for (int32 i = OpenIdx; i < In.Len(); ++i)
	{
		if (In[i] == '[')
		{
			++Depth;
		}
		else if (In[i] == ']')
		{
			--Depth;
			if (Depth == 0)
			{
				return i;
			}
		}
	}
	return INDEX_NONE;
}

// =============================================================================
// Expansion
// =============================================================================

FString UUWProceduralText::ExpandSymbol(FName Symbol, const FUWGrammar& InGrammar, int32 MaxDepth)
{
	if (Symbol.IsNone())
	{
		return FString();
	}

	TMap<FName, FString> Cache;
	TSet<FName> Active;
	return ResolveSymbol(Symbol, InGrammar, 0, MaxDepth, Cache, Active);
}

FString UUWProceduralText::ExpandString(const FString& InText, const FUWGrammar& InGrammar, int32 MaxDepth)
{
	TMap<FName, FString> Cache;
	TSet<FName> Active;
	return ExpandStringInternal(InText, InGrammar, 0, MaxDepth, Cache, Active);
}

FString UUWProceduralText::ResolveSymbol(FName Symbol, const FUWGrammar& InGrammar,
	int32 Depth, int32 MaxDepth,
	TMap<FName, FString>& SymbolCache, TSet<FName>& ActiveSymbols)
{
	// Already resolved once in this top-level expansion: reuse it, so two
	// references to #hero# name the same hero.
	if (const FString* Cached = SymbolCache.Find(Symbol))
	{
		return *Cached;
	}

	// The symbol is already being expanded further up the stack. Emitting its
	// name is what makes `a -> #a#` and `a -> #b# -> #a#` terminate at all.
	if (ActiveSymbols.Contains(Symbol))
	{
		return Symbol.ToString();
	}

	// Variables win over rules: they are the caller's grounding for this run.
	if (const FString* Var = Variables.Find(Symbol))
	{
		ActiveSymbols.Add(Symbol);
		FString Result = ExpandStringInternal(*Var, InGrammar, Depth + 1, MaxDepth, SymbolCache, ActiveSymbols);
		ActiveSymbols.Remove(Symbol);
		SymbolCache.Add(Symbol, Result);
		return Result;
	}

	const FUWGrammarRule* Rule = InGrammar.FindRule(Symbol);
	if (!Rule || Rule->Expansions.Num() == 0)
	{
		// Nothing carries this name. Emit it literally: a visible `greeting` in
		// the output points at the missing rule, where silence would not.
		return Symbol.ToString();
	}

	const FString Chosen = PickExpansion(Rule->Expansions);

	ActiveSymbols.Add(Symbol);
	FString Result = ExpandStringInternal(Chosen, InGrammar, Depth + 1, MaxDepth, SymbolCache, ActiveSymbols);
	ActiveSymbols.Remove(Symbol);

	SymbolCache.Add(Symbol, Result);
	return Result;
}

FString UUWProceduralText::ExpandStringInternal(const FString& InText, const FUWGrammar& InGrammar,
	int32 Depth, int32 MaxDepth,
	TMap<FName, FString>& SymbolCache, TSet<FName>& ActiveSymbols)
{
	// Second line of defence. Cycles are caught by ActiveSymbols; this only
	// stops grammars that are deep without being cyclic.
	if (Depth >= MaxDepth)
	{
		return InText;
	}

	FString Out;
	Out.Reserve(InText.Len() * 2);

	int32 i = 0;
	while (i < InText.Len())
	{
		const TCHAR C = InText[i];

		// ---- [key:value] assignment -----------------------------------------
		if (C == '[')
		{
			const int32 Close = FindMatchingBracket(InText, i);
			if (Close == INDEX_NONE)
			{
				// Never closed — emit the rest literally rather than guess.
				Out.Append(*InText + i, InText.Len() - i);
				break;
			}

			const FString Block = InText.Mid(i + 1, Close - i - 1);
			FString Key, Value;
			if (Block.Split(TEXT(":"), &Key, &Value))
			{
				Key.TrimStartAndEndInline();
				const FString Expanded = ExpandStringInternal(Value, InGrammar, Depth + 1, MaxDepth, SymbolCache, ActiveSymbols);
				if (!Key.IsEmpty())
				{
					Variables.Add(FName(*Key), Expanded);
					// An assignment re-grounds the symbol, so drop any cached
					// resolution of it from earlier in this expansion.
					SymbolCache.Remove(FName(*Key));
				}
			}
			// A bracket block with no colon carries no assignment and no text.

			i = Close + 1;
			continue;
		}

		// ---- #symbol.modifiers# ---------------------------------------------
		if (C == '#')
		{
			const int32 End = InText.Find(TEXT("#"), ESearchCase::CaseSensitive, ESearchDir::FromStart, i + 1);
			if (End == INDEX_NONE)
			{
				// Unmatched '#' — emit the rest literally.
				Out.Append(*InText + i, InText.Len() - i);
				break;
			}

			const FString Token = InText.Mid(i + 1, End - i - 1);
			if (Token.IsEmpty())
			{
				// "##" is an escaped literal '#'.
				Out.AppendChar('#');
				i = End + 1;
				continue;
			}

			FString SymbolName;
			TArray<FString> Modifiers;
			ParseSymbolToken(Token, SymbolName, Modifiers);

			FString Resolved = ResolveSymbol(FName(*SymbolName), InGrammar, Depth, MaxDepth, SymbolCache, ActiveSymbols);
			for (const FString& Mod : Modifiers)
			{
				Resolved = ParseModifier(Mod, Resolved);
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

// =============================================================================
// Stateless convenience
// =============================================================================

FString UUWProceduralText::GenerateFromRules(const TMap<FName, TArray<FString>>& Rules, FName RuleName, int32 Seed)
{
	const TArray<FString>* Expansions = Rules.Find(RuleName);
	if (!Expansions || Expansions->Num() == 0)
	{
		return FString();
	}

	// Build a grammar so the one expander serves both entry points; there is no
	// second algorithm to keep in step.
	FUWGrammar Grammar;
	Grammar.GrammarID = RuleName;
	Grammar.StartSymbol = RuleName.ToString();
	Grammar.Rules.Reserve(Rules.Num());
	for (const TPair<FName, TArray<FString>>& Pair : Rules)
	{
		Grammar.Rules.Emplace(Pair.Key, Pair.Value);
	}

	UUWProceduralText* Expander = NewObject<UUWProceduralText>();
	Expander->SetRandomSeed(Seed != 0 ? Seed : FMath::Rand());
	return Expander->ExpandSymbol(RuleName, Grammar, /*MaxDepth=*/ 32);
}
