// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Creator/UWWorldFormat.h"
#include "UWWorldSerializer.generated.h"

class UWorld;

/**
 * Serializes/deserializes between live UWorld and FUWWorldDocument.
 * Uses UE Reflection to extract UPROPERTY values from actors.
 * Static utility class — no state.
 */
UCLASS()
class UEWORLDSCORE_API UUWWorldSerializer : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// ===== World <-> Document =====

	UFUNCTION(BlueprintCallable, Category = "UW Creator|Serializer", meta = (WorldContext = "WorldContextObject"))
	static FUWWorldDocument WorldToDocument(const UObject* WorldContextObject);

	UFUNCTION(BlueprintCallable, Category = "UW Creator|Serializer", meta = (WorldContext = "WorldContextObject"))
	static bool DocumentToWorld(const UObject* WorldContextObject, const FUWWorldDocument& Document);

	// ===== Document <-> JSON String =====

	UFUNCTION(BlueprintCallable, Category = "UW Creator|Serializer")
	static FString DocumentToJson(const FUWWorldDocument& Document);

	UFUNCTION(BlueprintCallable, Category = "UW Creator|Serializer")
	static bool JsonToDocument(const FString& JsonString, FUWWorldDocument& OutDocument);

	// ===== Document <-> File =====

	UFUNCTION(BlueprintCallable, Category = "UW Creator|Serializer")
	static bool SaveDocumentToFile(const FUWWorldDocument& Document, const FString& FilePath);

	UFUNCTION(BlueprintCallable, Category = "UW Creator|Serializer")
	static bool LoadDocumentFromFile(const FString& FilePath, FUWWorldDocument& OutDocument);

	// ===== Actor <-> Record =====

	static FUWActorRecord ActorToRecord(AActor* Actor);
	static AActor* RecordToActor(UWorld* World, const FUWActorRecord& Record);

	// ===== Property Reflection =====

	static TMap<FString, FUWPropertyValue> ExtractProperties(UObject* Object);
	static void ApplyProperties(UObject* Object, const TMap<FString, FUWPropertyValue>& Properties);

private:
	static bool PropertyToValue(FProperty* Prop, const void* ValuePtr, FUWPropertyValue& OutValue);
	static bool ValueToProperty(FProperty* Prop, void* ValuePtr, const FUWPropertyValue& Value);
	static bool ShouldSerializeProperty(FProperty* Prop);
};
