// Copyright NALWorlds Team. All Rights Reserved.

#include "Creator/UWWorldFormat.h"

// ============================================================================
// FUWPropertyValue — Static Constructors
// ============================================================================

FUWPropertyValue FUWPropertyValue::FromBool(bool Value)
{
	FUWPropertyValue Result;
	Result.Type = TEXT("bool");
	Result.StringValue = Value ? TEXT("true") : TEXT("false");
	return Result;
}

FUWPropertyValue FUWPropertyValue::FromInt(int32 Value)
{
	FUWPropertyValue Result;
	Result.Type = TEXT("int");
	Result.StringValue = FString::FromInt(Value);
	return Result;
}

FUWPropertyValue FUWPropertyValue::FromFloat(float Value)
{
	FUWPropertyValue Result;
	Result.Type = TEXT("float");
	Result.StringValue = FString::SanitizeFloat(Value);
	return Result;
}

FUWPropertyValue FUWPropertyValue::FromString(const FString& Value)
{
	FUWPropertyValue Result;
	Result.Type = TEXT("string");
	Result.StringValue = Value;
	return Result;
}

FUWPropertyValue FUWPropertyValue::FromVector(const FVector& Value)
{
	FUWPropertyValue Result;
	Result.Type = TEXT("vector");
	Result.StringValue = Value.ToString();
	return Result;
}

FUWPropertyValue FUWPropertyValue::FromRotator(const FRotator& Value)
{
	FUWPropertyValue Result;
	Result.Type = TEXT("rotator");
	Result.StringValue = Value.ToString();
	return Result;
}

FUWPropertyValue FUWPropertyValue::FromTag(FGameplayTag Value)
{
	FUWPropertyValue Result;
	Result.Type = TEXT("tag");
	Result.StringValue = Value.GetTagName().ToString();
	return Result;
}

FUWPropertyValue FUWPropertyValue::FromClass(const FString& ClassPath)
{
	FUWPropertyValue Result;
	Result.Type = TEXT("class");
	Result.StringValue = ClassPath;
	return Result;
}

// ============================================================================
// FUWPropertyValue — Typed Getters
// ============================================================================

bool FUWPropertyValue::GetBool() const
{
	return StringValue.Equals(TEXT("true"), ESearchCase::IgnoreCase)
		|| StringValue.Equals(TEXT("1"), ESearchCase::IgnoreCase);
}

int32 FUWPropertyValue::GetInt() const
{
	return FCString::Atoi(*StringValue);
}

float FUWPropertyValue::GetFloat() const
{
	return FCString::Atof(*StringValue);
}

FString FUWPropertyValue::GetString() const
{
	return StringValue;
}

FVector FUWPropertyValue::GetVector() const
{
	FVector Result = FVector::ZeroVector;
	Result.InitFromString(StringValue);
	return Result;
}

FRotator FUWPropertyValue::GetRotator() const
{
	FRotator Result = FRotator::ZeroRotator;
	Result.InitFromString(StringValue);
	return Result;
}

FGameplayTag FUWPropertyValue::GetTag() const
{
	if (StringValue.IsEmpty())
	{
		return FGameplayTag();
	}
	return FGameplayTag::RequestGameplayTag(FName(*StringValue), false);
}

// ============================================================================
// FUWWorldDocument
// ============================================================================

FUWActorRecord* FUWWorldDocument::FindActor(const FString& ActorID)
{
	for (FUWActorRecord& Actor : Actors)
	{
		if (Actor.ActorID == ActorID)
		{
			return &Actor;
		}
	}
	return nullptr;
}

const FUWActorRecord* FUWWorldDocument::FindActor(const FString& ActorID) const
{
	for (const FUWActorRecord& Actor : Actors)
	{
		if (Actor.ActorID == ActorID)
		{
			return &Actor;
		}
	}
	return nullptr;
}

FString FUWWorldDocument::GenerateActorID(const FString& Prefix) const
{
	int32 Counter = Actors.Num();
	FString Candidate;

	do
	{
		Candidate = FString::Printf(TEXT("%s_%d"), *Prefix, Counter);
		Counter++;
	}
	while (FindActor(Candidate) != nullptr);

	return Candidate;
}

// ============================================================================
// Plugin-owned sections
// ============================================================================

bool FUWWorldDocument::HasExtension(const FString& SectionName) const
{
	const FJsonObjectWrapper* Found = Extensions.Find(SectionName);
	return Found && Found->JsonObject.IsValid();
}

TSharedPtr<FJsonObject> FUWWorldDocument::GetExtension(const FString& SectionName) const
{
	const FJsonObjectWrapper* Found = Extensions.Find(SectionName);
	return Found ? Found->JsonObject : nullptr;
}

void FUWWorldDocument::SetExtension(const FString& SectionName, const TSharedPtr<FJsonObject>& Section)
{
	if (SectionName.IsEmpty())
	{
		return;
	}

	if (!Section.IsValid())
	{
		Extensions.Remove(SectionName);
		return;
	}

	FJsonObjectWrapper Wrapper;
	Wrapper.JsonObject = Section;
	Extensions.Add(SectionName, MoveTemp(Wrapper));
}

bool FUWWorldDocument::RemoveExtension(const FString& SectionName)
{
	return Extensions.Remove(SectionName) > 0;
}
