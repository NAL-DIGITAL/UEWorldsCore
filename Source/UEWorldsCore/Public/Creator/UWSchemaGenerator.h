// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "UWSchemaGenerator.generated.h"

/**
 * Generates JSON Schema from UE Reflection metadata.
 * Walks UCLASS hierarchy starting from AUWPrimitive to enumerate
 * all spawnable classes, their properties, types, constraints, and defaults.
 * The output is a machine-readable schema the AI agent consumes.
 */
UCLASS()
class UEWORLDSCORE_API UUWSchemaGenerator : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Generate full schema for all registered UW classes */
	UFUNCTION(BlueprintCallable, Category = "UW Creator|Schema")
	static FString GenerateFullSchema();

	/** Generate schema for a specific class */
	UFUNCTION(BlueprintCallable, Category = "UW Creator|Schema")
	static FString GenerateClassSchema(UClass* Class);

	/** Get list of all spawnable UW classes with brief descriptions */
	UFUNCTION(BlueprintCallable, Category = "UW Creator|Schema")
	static FString GenerateClassCatalog();

	/** Generate schema for all available GameplayTags in the UW namespace */
	UFUNCTION(BlueprintCallable, Category = "UW Creator|Schema")
	static FString GenerateTagSchema();

private:
	/** Build JSON object for a single class */
	static TSharedPtr<FJsonObject> BuildClassSchema(UClass* Class);

	/** Build JSON object for a single property */
	static TSharedPtr<FJsonObject> BuildPropertySchema(FProperty* Prop);

	/** Extract metadata (ClampMin, ClampMax, ToolTip, etc.) from a property */
	static void ExtractPropertyMeta(FProperty* Prop, TSharedPtr<FJsonObject> Schema);

	/** Check if class is a concrete spawnable UW class */
	static bool IsSpawnableUWClass(UClass* Class);

	/** Get human-readable type name for a property */
	static FString GetPropertyTypeName(FProperty* Prop);
};
