// Copyright NALWorlds Team. All Rights Reserved.

#include "QuestGen/UWQuestTemplateLibrary.h"

#include "QuestGen/UWQuestGenTags.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

FPrimaryAssetId UUWQuestTemplateLibrary::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("UWQuestTemplateLibrary"), GetFName());
}

bool UUWQuestTemplateLibrary::GetTemplateByMotif(FName Motif, FUWQuestGenTemplate& OutTemplate) const
{
	for (const FUWQuestGenTemplate& T : Templates)
	{
		if (T.Motif == Motif)
		{
			OutTemplate = T;
			return true;
		}
	}
	return false;
}

TArray<FUWQuestGenTemplate> UUWQuestTemplateLibrary::GetTemplatesByMotif(FName Motif) const
{
	TArray<FUWQuestGenTemplate> Out;
	for (const FUWQuestGenTemplate& T : Templates)
	{
		if (T.Motif == Motif)
		{
			Out.Add(T);
		}
	}
	return Out;
}

FGameplayTag UUWQuestTemplateLibrary::DifficultyToTag(EUWQuestDifficulty Difficulty)
{
	switch (Difficulty)
	{
	case EUWQuestDifficulty::Easy:   return UWTags::QuestGenDifficulty_Easy;
	case EUWQuestDifficulty::Normal: return UWTags::QuestGenDifficulty_Normal;
	case EUWQuestDifficulty::Hard:   return UWTags::QuestGenDifficulty_Hard;
	case EUWQuestDifficulty::Epic:   return UWTags::QuestGenDifficulty_Epic;
	case EUWQuestDifficulty::Any:
	default:
		return FGameplayTag();
	}
}

bool UUWQuestTemplateLibrary::GetRandomTemplate(EUWQuestDifficulty Difficulty, int32 Seed, FUWQuestGenTemplate& OutTemplate) const
{
	if (Templates.Num() == 0)
	{
		return false;
	}

	const FGameplayTag DifficultyTag = DifficultyToTag(Difficulty);

	TArray<const FUWQuestGenTemplate*> Eligible;
	Eligible.Reserve(Templates.Num());
	for (const FUWQuestGenTemplate& T : Templates)
	{
		if (!DifficultyTag.IsValid() || T.DifficultyTag == DifficultyTag)
		{
			Eligible.Add(&T);
		}
	}
	if (Eligible.Num() == 0)
	{
		return false;
	}

	FRandomStream RNG;
	if (Seed == 0)
	{
		RNG.Initialize(FMath::Rand());
	}
	else
	{
		RNG.Initialize(Seed);
	}
	const int32 Index = RNG.RandRange(0, Eligible.Num() - 1);
	OutTemplate = *Eligible[Index];
	return true;
}

int32 UUWQuestTemplateLibrary::RemoveTemplate(FName TemplateID)
{
	return Templates.RemoveAll([&TemplateID](const FUWQuestGenTemplate& T) { return T.TemplateID == TemplateID; });
}

namespace UWQuestTemplateLibraryJson
{
	static bool ReadStringArray(const TSharedPtr<FJsonObject>& Obj, const FString& Field, TArray<FString>& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Obj->TryGetArrayField(Field, Arr) || Arr == nullptr)
		{
			return false;
		}
		Out.Reset(Arr->Num());
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			FString S;
			if (V.IsValid() && V->TryGetString(S))
			{
				Out.Add(S);
			}
		}
		return true;
	}

	static bool ReadNameArray(const TSharedPtr<FJsonObject>& Obj, const FString& Field, TArray<FName>& Out)
	{
		TArray<FString> Strings;
		if (!ReadStringArray(Obj, Field, Strings))
		{
			return false;
		}
		Out.Reset(Strings.Num());
		for (const FString& S : Strings)
		{
			Out.Add(FName(*S));
		}
		return true;
	}

	static bool ParseGrammarRule(const TSharedPtr<FJsonObject>& Obj, FUWGrammarRule& OutRule)
	{
		FString SymbolStr;
		if (!Obj->TryGetStringField(TEXT("symbol"), SymbolStr) || SymbolStr.IsEmpty())
		{
			return false;
		}
		OutRule.Symbol = FName(*SymbolStr);
		ReadStringArray(Obj, TEXT("expansions"), OutRule.Expansions);
		return OutRule.Expansions.Num() > 0;
	}

	static bool ParseTemplate(const TSharedPtr<FJsonObject>& Obj, FUWQuestGenTemplate& OutTemplate)
	{
		FString TemplateIDStr;
		if (!Obj->TryGetStringField(TEXT("templateID"), TemplateIDStr) || TemplateIDStr.IsEmpty())
		{
			return false;
		}
		OutTemplate.TemplateID = FName(*TemplateIDStr);

		FString MotifStr;
		if (Obj->TryGetStringField(TEXT("motif"), MotifStr))
		{
			OutTemplate.Motif = FName(*MotifStr);
		}

		FString TitleSymbol;
		if (Obj->TryGetStringField(TEXT("titleSymbol"), TitleSymbol)) { OutTemplate.TitleSymbol = TitleSymbol; }
		FString DescSymbol;
		if (Obj->TryGetStringField(TEXT("descriptionSymbol"), DescSymbol)) { OutTemplate.DescriptionSymbol = DescSymbol; }

		int32 IntVal = 0;
		if (Obj->TryGetNumberField(TEXT("minObjectiveCount"), IntVal)) { OutTemplate.MinObjectiveCount = IntVal; }
		if (Obj->TryGetNumberField(TEXT("maxObjectiveCount"), IntVal)) { OutTemplate.MaxObjectiveCount = IntVal; }
		if (Obj->TryGetNumberField(TEXT("baseXP"), IntVal))            { OutTemplate.BaseXP = IntVal; }
		if (Obj->TryGetNumberField(TEXT("baseCurrency"), IntVal))      { OutTemplate.BaseCurrency = IntVal; }

		ReadNameArray(Obj, TEXT("requiredEntities"), OutTemplate.RequiredEntities);

		const TArray<TSharedPtr<FJsonValue>>* GrammarArr = nullptr;
		if (Obj->TryGetArrayField(TEXT("narrativeGrammar"), GrammarArr) && GrammarArr != nullptr)
		{
			OutTemplate.NarrativeGrammar.Reset(GrammarArr->Num());
			for (const TSharedPtr<FJsonValue>& V : *GrammarArr)
			{
				const TSharedPtr<FJsonObject>* RuleObj = nullptr;
				if (V.IsValid() && V->TryGetObject(RuleObj) && RuleObj != nullptr)
				{
					FUWGrammarRule Rule;
					if (ParseGrammarRule(*RuleObj, Rule))
					{
						OutTemplate.NarrativeGrammar.Add(MoveTemp(Rule));
					}
				}
			}
		}
		return true;
	}
}

bool UUWQuestTemplateLibrary::LoadFromJsonString(const FString& JsonString)
{
	TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(JsonString);
	TSharedPtr<FJsonObject> Root;
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}

	const TArray<TSharedPtr<FJsonValue>>* TemplatesArr = nullptr;
	if (!Root->TryGetArrayField(TEXT("templates"), TemplatesArr) || TemplatesArr == nullptr)
	{
		return false;
	}

	int32 LoadedCount = 0;
	for (const TSharedPtr<FJsonValue>& V : *TemplatesArr)
	{
		const TSharedPtr<FJsonObject>* TemplObj = nullptr;
		if (V.IsValid() && V->TryGetObject(TemplObj) && TemplObj != nullptr)
		{
			FUWQuestGenTemplate Templ;
			if (UWQuestTemplateLibraryJson::ParseTemplate(*TemplObj, Templ))
			{
				Templates.Add(MoveTemp(Templ));
				++LoadedCount;
			}
		}
	}
	return LoadedCount > 0;
}

bool UUWQuestTemplateLibrary::LoadFromJsonFile(const FString& FilePath)
{
	FString JsonContent;
	if (!FFileHelper::LoadFileToString(JsonContent, *FilePath))
	{
		return false;
	}
	return LoadFromJsonString(JsonContent);
}
