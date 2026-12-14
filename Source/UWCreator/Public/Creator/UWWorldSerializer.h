// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Creator/UWWorldFormat.h"
#include "UWWorldSerializer.generated.h"

class UWorld;

/** Binary world format constants.
 *  Layout: [4 magic] [1 version] [1 compression] [4 uncompressed_size] [payload]
 *  Legacy JSON files (starting with '{') are auto-detected on load. */
namespace UWWorldFormat
{
	constexpr uint8 MAGIC[] = {'U', 'W', 'L', 'D'};
	constexpr int32 MAGIC_SIZE = 4;
	constexpr uint8 FORMAT_VERSION = 2;
	constexpr int32 CURRENT_SCHEMA_VERSION = 2;
	constexpr uint8 COMPRESSION_NONE = 0;
	constexpr uint8 COMPRESSION_OODLE = 1;
	constexpr int32 HEADER_SIZE = 10; // 4 magic + 1 version + 1 compression + 4 uncompressed size
}

/**
 * Serializes/deserializes between live UWorld and FUWWorldDocument.
 * Uses UE Reflection to extract UPROPERTY values from actors.
 * Static utility class — no state.
 */
UCLASS()
class UWCREATOR_API UUWWorldSerializer : public UBlueprintFunctionLibrary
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

	// ===== Document <-> Binary Buffer =====

	/** Serialize document to compressed binary buffer (UWLD format v2). */
	static bool DocumentToBuffer(const FUWWorldDocument& Document, TArray<uint8>& OutBuffer);

	/** Deserialize from binary buffer. Auto-detects UWLD binary vs legacy JSON. */
	static bool BufferToDocument(const TArray<uint8>& Buffer, FUWWorldDocument& OutDocument);

	// ===== Document <-> File =====

	/** Save document in compressed binary format (UWLD v2). */
	UFUNCTION(BlueprintCallable, Category = "UW Creator|Serializer")
	static bool SaveDocumentToFile(const FUWWorldDocument& Document, const FString& FilePath);

	/** Load document from file. Auto-detects UWLD binary or legacy JSON format. */
	UFUNCTION(BlueprintCallable, Category = "UW Creator|Serializer")
	static bool LoadDocumentFromFile(const FString& FilePath, FUWWorldDocument& OutDocument);

	// ===== Actor <-> Record =====

	static FUWActorRecord ActorToRecord(AActor* Actor);
	static AActor* RecordToActor(UWorld* World, const FUWActorRecord& Record);

	// ===== Schema Evolution & Logical Class Aliases =====

	/** Resolve a logical primitive alias (e.g. "uw:door") or legacy module path to its canonical UE class path. */
	UFUNCTION(BlueprintCallable, Category = "UW Creator|Serializer")
	static FString ResolveClassPath(const FString& ClassPathOrAlias);

	/** Return the stable logical alias (e.g. "uw:door") for a canonical UE class path, or empty if none registered. */
	UFUNCTION(BlueprintCallable, Category = "UW Creator|Serializer")
	static FString GetLogicalAliasForClassPath(const FString& ClassPath);

	/** Return a copy of the full logical alias -> canonical class path registry. */
	UFUNCTION(BlueprintCallable, Category = "UW Creator|Serializer")
	static TMap<FString, FString> GetAllLogicalAliases();

	/** Deterministically migrate an older world document schema in-place to CURRENT_SCHEMA_VERSION. Returns true if modified. */
	UFUNCTION(BlueprintCallable, Category = "UW Creator|Serializer")
	static bool MigrateDocument(FUWWorldDocument& Document);

	// ===== Property Reflection =====

	static TMap<FString, FUWPropertyValue> ExtractProperties(UObject* Object);
	static void ApplyProperties(UObject* Object, const TMap<FString, FUWPropertyValue>& Properties);

private:
	static bool PropertyToValue(FProperty* Prop, const void* ValuePtr, FUWPropertyValue& OutValue);
	static bool ValueToProperty(FProperty* Prop, void* ValuePtr, const FUWPropertyValue& Value);
	static bool ShouldSerializeProperty(FProperty* Prop);
};
