// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWAgentTypes.generated.h"

/** Parameter schema for a single command parameter */
USTRUCT(BlueprintType)
struct FUWAgentParamSchema
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "UW|Agent")
	FString Name;

	/** Type hint: "float", "int", "string", "bool", "vector" */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Agent")
	FString Type;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Agent")
	FString Description;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Agent")
	bool bRequired = true;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Agent")
	FString DefaultValue;
};

/** Command descriptor for introspection and documentation */
USTRUCT(BlueprintType)
struct FUWAgentCommandSchema
{
	GENERATED_BODY()

	/** Dotted command name, e.g. "player.jump" */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Agent")
	FString Name;

	/** Category prefix, e.g. "player", "combat", "match" */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Agent")
	FString Category;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Agent")
	FString Description;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Agent")
	TArray<FUWAgentParamSchema> Params;
};

/** Command execution result */
USTRUCT(BlueprintType)
struct FUWAgentResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "UW|Agent")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Agent")
	FString Message;

	/** JSON string for structured return data */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Agent")
	FString Data;

	static FUWAgentResult Ok(const FString& Msg = TEXT("OK"), const FString& JsonData = TEXT(""))
	{
		FUWAgentResult R;
		R.bSuccess = true;
		R.Message = Msg;
		R.Data = JsonData;
		return R;
	}

	static FUWAgentResult Fail(const FString& Msg)
	{
		FUWAgentResult R;
		R.bSuccess = false;
		R.Message = Msg;
		return R;
	}
};

/** Command parameters — simple key-value map */
USTRUCT(BlueprintType)
struct FUWAgentParams
{
	GENERATED_BODY()

	TMap<FString, FString> Values;

	FString Get(const FString& Key, const FString& Default = TEXT("")) const
	{
		const FString* V = Values.Find(Key);
		return V ? *V : Default;
	}

	float GetFloat(const FString& Key, float Default = 0.f) const
	{
		const FString* V = Values.Find(Key);
		return V ? FCString::Atof(**V) : Default;
	}

	int32 GetInt(const FString& Key, int32 Default = 0) const
	{
		const FString* V = Values.Find(Key);
		return V ? FCString::Atoi(**V) : Default;
	}

	bool GetBool(const FString& Key, bool Default = false) const
	{
		const FString* V = Values.Find(Key);
		return V ? V->ToBool() : Default;
	}

	bool Has(const FString& Key) const { return Values.Contains(Key); }
};
