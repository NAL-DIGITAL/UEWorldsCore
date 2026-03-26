// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Creator/UWLevelLink.h"
#include "UWWorldFormat.generated.h"

/** Variant property value for JSON serialization */
USTRUCT(BlueprintType)
struct UWCREATOR_API FUWPropertyValue
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Type; // "bool", "int", "float", "string", "vector", "rotator", "color", "tag", "class", "object", "array"

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString StringValue;

	// Convenience constructors
	static FUWPropertyValue FromBool(bool Value);
	static FUWPropertyValue FromInt(int32 Value);
	static FUWPropertyValue FromFloat(float Value);
	static FUWPropertyValue FromString(const FString& Value);
	static FUWPropertyValue FromVector(const FVector& Value);
	static FUWPropertyValue FromRotator(const FRotator& Value);
	static FUWPropertyValue FromTag(FGameplayTag Value);
	static FUWPropertyValue FromClass(const FString& ClassPath);

	// Typed getters — parse StringValue back to target type
	bool GetBool() const;
	int32 GetInt() const;
	float GetFloat() const;
	FString GetString() const;
	FVector GetVector() const;
	FRotator GetRotator() const;
	FGameplayTag GetTag() const;
};

/** Single component record within an actor */
USTRUCT(BlueprintType)
struct UWCREATOR_API FUWComponentRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ComponentName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ComponentClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FString, FUWPropertyValue> Properties;
};

/** Single actor record in the world document */
USTRUCT(BlueprintType)
struct UWCREATOR_API FUWActorRecord
{
	GENERATED_BODY()

	/** Unique ID for this actor within the document */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ActorID;

	/** Display name shown in editor */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DisplayName;

	/** Full class path (e.g., "/Script/UEWorldsGameplay.UWSwitch") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ClassPath;

	/** World transform */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector Scale = FVector::OneVector;

	/** Property overrides (property name -> value) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FString, FUWPropertyValue> Properties;

	/** Component overrides */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FUWComponentRecord> Components;

	/** Tags applied to this actor */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTagContainer Tags;

	/** Parent actor ID for attachment (empty = root) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ParentActorID;

	/** Folder path for organizational hierarchy */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString FolderPath;

	/** Distance from spawn point in UE units (computed at save time, 0 = unknown).
	 *  Used by UUWProgressiveLoader to determine spawn priority bands. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float SpawnPriority = 0.0f;

	// ========== Template Inheritance (CDDA-style) ==========

	/** Template this actor inherits from (empty = standalone actor) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString TemplateID;

	/** If true, this record is a template definition, not a placed actor */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bIsTemplate = false;

	/** Additive numeric modifiers applied after template inheritance: PropertyName -> delta */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FString, float> RelativeModifiers;

	/** Multiplicative numeric modifiers: PropertyName -> multiplier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FString, float> ProportionalModifiers;

	/** Tags to append after template inheritance */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTagContainer ExtendTags;

	/** Tags to remove after template inheritance */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTagContainer DeleteTags;
};

/** Connection between two primitives */
USTRUCT(BlueprintType)
struct UWCREATOR_API FUWConnectionRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString SourceActorID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString TargetActorID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString SignalName;
};

/** World-level metadata */
USTRUCT(BlueprintType)
struct UWCREATOR_API FUWWorldMetadata
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString WorldName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Author;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 FormatVersion = 1;

	/** ISO 8601 string — use FDateTime::ToIso8601() for serialization, not raw FDateTime */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString CreatedAt;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ModifiedAt;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTagContainer WorldTags;

	/** Game mode class to use */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString GameModeClass;

	/** World-level settings (key -> value) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FString, FUWPropertyValue> Settings;
};

/** Complete world document — the root serialization unit */
USTRUCT(BlueprintType)
struct UWCREATOR_API FUWWorldDocument
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FUWWorldMetadata Metadata;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FUWActorRecord> Actors;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FUWConnectionRecord> Connections;

	/** Links to other levels for seamless streaming transitions */
	UPROPERTY()
	TArray<FUWLevelLink> LinkedLevels;

	/** Find actor record by ID */
	FUWActorRecord* FindActor(const FString& ActorID);
	const FUWActorRecord* FindActor(const FString& ActorID) const;

	/** Generate a unique actor ID */
	FString GenerateActorID(const FString& Prefix = TEXT("Actor")) const;
};
