// Copyright NALWorlds Team. All Rights Reserved.

#include "BTPP/UWBTBlackboard.h"
#include "GameFramework/Actor.h"
#include "UWAI.h"

namespace UWBTBBPrivate
{
	static const TCHAR* TAG_STRING = TEXT("S");
	static const TCHAR* TAG_FLOAT  = TEXT("F");
	static const TCHAR* TAG_INT    = TEXT("I");
	static const TCHAR* TAG_BOOL   = TEXT("B");
	static const TCHAR* TAG_VECTOR = TEXT("V");
	static const TCHAR* TAG_ACTOR  = TEXT("A");

	static FString MakeTagged(const TCHAR* Tag, const FString& Payload)
	{
		return FString::Printf(TEXT("%s|%s"), Tag, *Payload);
	}
}

UUWBTBlackboard::UUWBTBlackboard()
{
}

void UUWBTBlackboard::Internal_Set(FName Key, const FString& Tagged)
{
	FString Old;
	const bool bHad = Storage.Contains(Key);
	if (bHad)
	{
		Old = Storage[Key];
	}
	Storage.Add(Key, Tagged);
	OnEntryChanged.Broadcast(Key, Old, Tagged, /*bRemoved=*/ false);
}

bool UUWBTBlackboard::ExtractTagged(const FString& Tagged, const FString& ExpectedTag, FString& OutPayload) const
{
	int32 PipeIdx = INDEX_NONE;
	if (!Tagged.FindChar(TEXT('|'), PipeIdx))
	{
		return false;
	}
	const FString Tag = Tagged.Left(PipeIdx);
	if (!Tag.Equals(ExpectedTag, ESearchCase::CaseSensitive))
	{
		return false;
	}
	OutPayload = Tagged.Mid(PipeIdx + 1);
	return true;
}

void UUWBTBlackboard::SetString(FName Key, const FString& Value)
{
	Internal_Set(Key, UWBTBBPrivate::MakeTagged(UWBTBBPrivate::TAG_STRING, Value));
}

void UUWBTBlackboard::SetFloat(FName Key, float Value)
{
	Internal_Set(Key, UWBTBBPrivate::MakeTagged(UWBTBBPrivate::TAG_FLOAT, FString::SanitizeFloat(Value)));
}

void UUWBTBlackboard::SetInt(FName Key, int32 Value)
{
	Internal_Set(Key, UWBTBBPrivate::MakeTagged(UWBTBBPrivate::TAG_INT, FString::FromInt(Value)));
}

void UUWBTBlackboard::SetBool(FName Key, bool Value)
{
	Internal_Set(Key, UWBTBBPrivate::MakeTagged(UWBTBBPrivate::TAG_BOOL, Value ? TEXT("1") : TEXT("0")));
}

void UUWBTBlackboard::SetVector(FName Key, FVector Value)
{
	const FString Payload = FString::Printf(TEXT("%f,%f,%f"), Value.X, Value.Y, Value.Z);
	Internal_Set(Key, UWBTBBPrivate::MakeTagged(UWBTBBPrivate::TAG_VECTOR, Payload));
}

void UUWBTBlackboard::SetActor(FName Key, AActor* Value)
{
	const FString Path = Value ? Value->GetPathName() : TEXT("");
	Internal_Set(Key, UWBTBBPrivate::MakeTagged(UWBTBBPrivate::TAG_ACTOR, Path));
	ActorStorage.Add(Key, Value);
}

bool UUWBTBlackboard::GetString(FName Key, FString& OutValue) const
{
	const FString* Tagged = Storage.Find(Key);
	if (!Tagged) return false;
	// String accessor is permissive: return payload regardless of tag.
	int32 PipeIdx = INDEX_NONE;
	if (Tagged->FindChar(TEXT('|'), PipeIdx))
	{
		OutValue = Tagged->Mid(PipeIdx + 1);
		return true;
	}
	OutValue = *Tagged;
	return true;
}

bool UUWBTBlackboard::GetFloat(FName Key, float& OutValue) const
{
	const FString* Tagged = Storage.Find(Key);
	if (!Tagged) return false;
	FString Payload;
	if (ExtractTagged(*Tagged, UWBTBBPrivate::TAG_FLOAT, Payload))
	{
		OutValue = FCString::Atof(*Payload);
		return true;
	}
	if (ExtractTagged(*Tagged, UWBTBBPrivate::TAG_INT, Payload))
	{
		OutValue = static_cast<float>(FCString::Atoi(*Payload));
		return true;
	}
	return false;
}

bool UUWBTBlackboard::GetInt(FName Key, int32& OutValue) const
{
	const FString* Tagged = Storage.Find(Key);
	if (!Tagged) return false;
	FString Payload;
	if (ExtractTagged(*Tagged, UWBTBBPrivate::TAG_INT, Payload))
	{
		OutValue = FCString::Atoi(*Payload);
		return true;
	}
	if (ExtractTagged(*Tagged, UWBTBBPrivate::TAG_FLOAT, Payload))
	{
		OutValue = FMath::RoundToInt(FCString::Atof(*Payload));
		return true;
	}
	return false;
}

bool UUWBTBlackboard::GetBool(FName Key, bool& OutValue) const
{
	const FString* Tagged = Storage.Find(Key);
	if (!Tagged) return false;
	FString Payload;
	if (ExtractTagged(*Tagged, UWBTBBPrivate::TAG_BOOL, Payload))
	{
		OutValue = Payload == TEXT("1") || Payload.Equals(TEXT("true"), ESearchCase::IgnoreCase);
		return true;
	}
	return false;
}

bool UUWBTBlackboard::GetVector(FName Key, FVector& OutValue) const
{
	const FString* Tagged = Storage.Find(Key);
	if (!Tagged) return false;
	FString Payload;
	if (!ExtractTagged(*Tagged, UWBTBBPrivate::TAG_VECTOR, Payload))
	{
		return false;
	}
	TArray<FString> Parts;
	Payload.ParseIntoArray(Parts, TEXT(","), /*CullEmpty*/ true);
	if (Parts.Num() != 3) return false;
	OutValue = FVector(
		FCString::Atof(*Parts[0]),
		FCString::Atof(*Parts[1]),
		FCString::Atof(*Parts[2]));
	return true;
}

AActor* UUWBTBlackboard::GetActor(FName Key) const
{
	if (const TWeakObjectPtr<AActor>* Weak = ActorStorage.Find(Key))
	{
		return Weak->Get();
	}
	return nullptr;
}

bool UUWBTBlackboard::HasKey(FName Key) const
{
	return Storage.Contains(Key);
}

void UUWBTBlackboard::RemoveKey(FName Key)
{
	FString Old;
	if (Storage.RemoveAndCopyValue(Key, Old))
	{
		ActorStorage.Remove(Key);
		OnEntryChanged.Broadcast(Key, Old, FString(), /*bRemoved=*/ true);
	}
}

void UUWBTBlackboard::ClearAll()
{
	const TArray<FName> Keys = [&]() { TArray<FName> K; Storage.GetKeys(K); return K; }();
	for (const FName& Key : Keys)
	{
		RemoveKey(Key);
	}
}

void UUWBTBlackboard::ApplyEntries(const TArray<FUWBTBlackboardEntry>& Entries)
{
	for (const FUWBTBlackboardEntry& Entry : Entries)
	{
		// Heuristic detection of typed payload prefixes:
		//   f:NUM  -> float
		//   i:NUM  -> int
		//   b:0/1  -> bool
		//   v:X,Y,Z -> vector
		//   anything else -> string
		const FString& V = Entry.Value;
		if (V.StartsWith(TEXT("f:")))
		{
			SetFloat(Entry.Key, FCString::Atof(*V.Mid(2)));
		}
		else if (V.StartsWith(TEXT("i:")))
		{
			SetInt(Entry.Key, FCString::Atoi(*V.Mid(2)));
		}
		else if (V.StartsWith(TEXT("b:")))
		{
			const FString Rest = V.Mid(2);
			SetBool(Entry.Key, Rest == TEXT("1") || Rest.Equals(TEXT("true"), ESearchCase::IgnoreCase));
		}
		else if (V.StartsWith(TEXT("v:")))
		{
			TArray<FString> Parts;
			V.Mid(2).ParseIntoArray(Parts, TEXT(","), true);
			if (Parts.Num() == 3)
			{
				SetVector(Entry.Key,
					FVector(FCString::Atof(*Parts[0]),
							FCString::Atof(*Parts[1]),
							FCString::Atof(*Parts[2])));
			}
			else
			{
				SetString(Entry.Key, V);
			}
		}
		else
		{
			SetString(Entry.Key, V);
		}
	}
}
