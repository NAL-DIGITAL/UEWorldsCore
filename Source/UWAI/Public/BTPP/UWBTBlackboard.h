// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "BTPP/UWBTPPTypes.h"
#include "UWBTBlackboard.generated.h"

class AActor;

/**
 * Change notification for blackboard subscribers.
 *
 * Fires AFTER the value has been updated.
 *  - For SetXxx new value paths, OldValue holds the previous string repr.
 *  - For RemoveKey, NewValue is empty and bRemoved=true.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(
	FUWBTBlackboardChanged,
	FName, Key,
	const FString&, OldValue,
	const FString&, NewValue,
	bool, bRemoved);

/**
 * Typed key-value store shared across all nodes of a single tree instance.
 *
 * Storage is a tagged-string TMap (`<TYPE>|<payload>`). Typed accessors
 * encode/decode that tag transparently so authors can mix types under
 * one map without losing information when serializing to XML / DataAssets.
 *
 * Thread affinity: game thread only.
 */
UCLASS(BlueprintType)
class UWAI_API UUWBTBlackboard : public UObject
{
	GENERATED_BODY()

public:
	UUWBTBlackboard();

	// ----- Setters -----
	UFUNCTION(BlueprintCallable, Category = "BTPP|Blackboard")
	void SetString(FName Key, const FString& Value);

	UFUNCTION(BlueprintCallable, Category = "BTPP|Blackboard")
	void SetFloat(FName Key, float Value);

	UFUNCTION(BlueprintCallable, Category = "BTPP|Blackboard")
	void SetInt(FName Key, int32 Value);

	UFUNCTION(BlueprintCallable, Category = "BTPP|Blackboard")
	void SetBool(FName Key, bool Value);

	UFUNCTION(BlueprintCallable, Category = "BTPP|Blackboard")
	void SetVector(FName Key, FVector Value);

	UFUNCTION(BlueprintCallable, Category = "BTPP|Blackboard")
	void SetActor(FName Key, AActor* Value);

	// ----- Getters (return whether key existed/decoded) -----
	UFUNCTION(BlueprintCallable, Category = "BTPP|Blackboard")
	bool GetString(FName Key, FString& OutValue) const;

	UFUNCTION(BlueprintCallable, Category = "BTPP|Blackboard")
	bool GetFloat(FName Key, float& OutValue) const;

	UFUNCTION(BlueprintCallable, Category = "BTPP|Blackboard")
	bool GetInt(FName Key, int32& OutValue) const;

	UFUNCTION(BlueprintCallable, Category = "BTPP|Blackboard")
	bool GetBool(FName Key, bool& OutValue) const;

	UFUNCTION(BlueprintCallable, Category = "BTPP|Blackboard")
	bool GetVector(FName Key, FVector& OutValue) const;

	UFUNCTION(BlueprintCallable, Category = "BTPP|Blackboard")
	AActor* GetActor(FName Key) const;

	// ----- Bulk / utility -----
	UFUNCTION(BlueprintCallable, Category = "BTPP|Blackboard")
	bool HasKey(FName Key) const;

	UFUNCTION(BlueprintCallable, Category = "BTPP|Blackboard")
	void RemoveKey(FName Key);

	UFUNCTION(BlueprintCallable, Category = "BTPP|Blackboard")
	void ClearAll();

	UFUNCTION(BlueprintCallable, Category = "BTPP|Blackboard")
	void ApplyEntries(const TArray<FUWBTBlackboardEntry>& Entries);

	/** Returns a copy of raw tagged values; mostly for debug / serialization. */
	UFUNCTION(BlueprintCallable, Category = "BTPP|Blackboard")
	TMap<FName, FString> GetAllRaw() const { return Storage; }

	UPROPERTY(BlueprintAssignable, Category = "BTPP|Blackboard")
	FUWBTBlackboardChanged OnEntryChanged;

private:
	/** Tagged raw string values: e.g. "FLOAT|3.14", "VECTOR|10,20,30", "STRING|hello". */
	UPROPERTY()
	TMap<FName, FString> Storage;

	/** Weak refs are kept separately to survive GC. */
	UPROPERTY()
	TMap<FName, TWeakObjectPtr<AActor>> ActorStorage;

	void Internal_Set(FName Key, const FString& Tagged);
	bool ExtractTagged(const FString& Tagged, const FString& ExpectedTag, FString& OutPayload) const;
};
