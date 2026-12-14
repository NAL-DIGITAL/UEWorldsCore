// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ToolsetRegistry/ToolsetDefinition.h"
#include "UWCreatorToolset.generated.h"

/// Summary entry for a Worlds-as-Text (*.uworld.json) document discovered on disk.
USTRUCT(BlueprintType)
struct UWCREATORTOOLSET_API FUWWorldDocumentSummary
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	FString FilePath;

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	FString WorldName;

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	int32 SchemaVersion = 0;

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	int32 ActorCount = 0;

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	int32 ConnectionCount = 0;

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	FString StyleTheme;
};

/// Result of validating a *.uworld.json document.
USTRUCT(BlueprintType)
struct UWCREATORTOOLSET_API FUWWorldValidationReport
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	bool bValid = false;

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	int32 SchemaVersion = 0;

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	int32 ActorCount = 0;

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	int32 ConnectionCount = 0;

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	TArray<FString> Errors;

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	TArray<FString> Warnings;
};

/// Mapping between a logical uw:* primitive alias and its canonical UE C++ class path.
USTRUCT(BlueprintType)
struct UWCREATORTOOLSET_API FUWPrimitiveAliasEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	FString LogicalAlias;

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	FString CanonicalClassPath;
};

/// Live primitive signal-wiring entry inspected from the active Editor world.
USTRUCT(BlueprintType)
struct UWCREATORTOOLSET_API FUWPrimitiveSignalNode
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	FString ActorName;

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	FString PrimitiveID;

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	FString ClassPath;

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	FString LogicalAlias;

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadWrite, Category = "NALWorlds|MCP")
	TArray<FString> ConnectedTargets;
};

/// Native UE 5.9 MCP Toolset exposing NALWorlds Worlds-as-Text (*.uworld.json),
/// logical primitive aliases (uw:*), 3-axis UW.* taxonomy queries, and signal graph
/// inspection directly through UE 5.9 ModelContextProtocol (127.0.0.1:8000/mcp).
UCLASS(BlueprintType, Hidden)
class UWCREATORTOOLSET_API UUWCreatorToolset : public UToolsetDefinition
{
	GENERATED_BODY()

public:
	/**
	 * Lists all *.uworld.json world documents under Content/Worlds.
	 * @return Sorted list of world document summaries (path, name, schema version, actor/connection counts, style theme).
	 */
	UFUNCTION(meta = (AICallable, AIAccessMode = "Read"), Category = "NALWorlds")
	static TArray<FUWWorldDocumentSummary> ListWorldDocuments();

	/**
	 * Validates a *.uworld.json world file on disk (JSON syntax, schema migration, duplicate ActorIDs,
	 * resolvable ClassPath/uw:* aliases, and signal connection endpoint integrity).
	 * @param FilePath Absolute path or project-Content-relative path (e.g. "Worlds/Arena.uworld.json").
	 */
	UFUNCTION(meta = (AICallable, AIAccessMode = "Read"), Category = "NALWorlds")
	static FUWWorldValidationReport ValidateWorldDocument(const FString& FilePath);

	/**
	 * Resolves a logical primitive alias (e.g. "uw:door") or legacy path to its canonical UE class path,
	 * or performs reverse lookup from a canonical path to its uw:* alias.
	 */
	UFUNCTION(meta = (AICallable, AIAccessMode = "Read"), Category = "NALWorlds")
	static FUWPrimitiveAliasEntry ResolvePrimitiveAlias(const FString& AliasOrClassPath);

	/**
	 * Returns the complete sorted catalog of stable uw:* logical primitive aliases.
	 */
	UFUNCTION(meta = (AICallable, AIAccessMode = "Read"), Category = "NALWorlds")
	static TArray<FUWPrimitiveAliasEntry> ListPrimitiveAliases();

	/**
	 * Queries registered NALWorlds 3-axis gameplay tags under a given prefix
	 * (e.g. "UW.Taxonomy", "UW.Property", "UW.Affordance", "UW.Goods", "UW.Biome").
	 * Defaults to "UW" if AxisPrefix is empty.
	 */
	UFUNCTION(meta = (AICallable, AIAccessMode = "Read"), Category = "NALWorlds")
	static TArray<FString> QueryTaxonomyTags(const FString& AxisPrefix);

	/**
	 * Inspects all AUWPrimitive actors in the active Editor world, returning their IDs,
	 * logical aliases, transforms, and outgoing signal connections.
	 */
	UFUNCTION(meta = (AICallable, AIAccessMode = "Read"), Category = "NALWorlds")
	static TArray<FUWPrimitiveSignalNode> InspectEditorWorldSignals();

	/**
	 * Serializes the active Editor world to a schema-v2 FUWWorldDocument JSON string.
	 * @param WorldName Optional override for Metadata.WorldName.
	 */
	UFUNCTION(meta = (AICallable, AIAccessMode = "Read"), Category = "NALWorlds")
	static FString ExportEditorWorldToJson(const FString& WorldName);
};
