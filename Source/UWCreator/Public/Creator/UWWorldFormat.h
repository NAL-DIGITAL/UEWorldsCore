// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "JsonObjectWrapper.h"
#include "Core/UWStyleBible.h"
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

	// ========== Nesting (one document placed inside another) ==========

	/**
	 * This record is not an actor but another document standing here.
	 *
	 * The record's own transform is where it stands; `ClassPath` and `Properties` are ignored.
	 * `FUWDocumentComposer` replaces the record with the contents of that document, with every ID
	 * inside it prefixed by this record's `ActorID` and a slash — so `hall/door_left` reads as what
	 * it is, and greps as what it is.
	 *
	 * The difference from `TemplateID`: a template is one actor inheriting from another, a
	 * DocumentRef is a whole scene placed inside a scene.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DocumentRef;

	/**
	 * Changes to make to the placed document, keyed `InnerActorID.PropertyName`.
	 *
	 * `Location`, `Rotation` and `Scale` are understood as the actor's own transform; anything else
	 * lands in that actor's `Properties`. Deeper actors are reached through their own prefix, as in
	 * `wing/door.bLocked`.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FString, FUWPropertyValue> Overrides;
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

	/** Logical schema version for deterministic world document migrations (0/1 = legacy, 2 = logical aliases). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 SchemaVersion = 2;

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

	/** Style Bible constraints for style-locked AI world authoring */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FUWWorldStyleBible StyleBible;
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

	/**
	 * Sections owned by a plugin rather than by the world format, keyed by section name
	 * ("uwlife.population", "uwlife.storylets", ...).
	 *
	 * Why opaque JSON and not typed fields: a typed `TArray<FUWLResident>` here would make
	 * UWCreator depend on the plugin that defines the type, and the dependency runs the
	 * wrong way - the world format is the older, lower thing. An FJsonObjectWrapper is a
	 * real nested JSON object in every one of the three formats a document is written in
	 * (text .uworld.json, the JSON string, and the compressed UWLD buffer, all of which go
	 * through FJsonObjectConverter), and it round-trips through an editor where the owning
	 * plugin is NOT enabled instead of being silently dropped on the next save.
	 *
	 * A section is authored content and therefore part of the world: it publishes with the
	 * document and is covered by the same SHA-256 verification.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FString, FJsonObjectWrapper> Extensions;

	/** True when a section of that name is present and carries an object. */
	bool HasExtension(const FString& SectionName) const;

	/** The section's object, or null when absent. */
	TSharedPtr<FJsonObject> GetExtension(const FString& SectionName) const;

	/** Adds or replaces a section. A null object removes it, so "write what I have" and
	 *  "I have nothing" do not need two call sites. */
	void SetExtension(const FString& SectionName, const TSharedPtr<FJsonObject>& Section);

	/** Drops a section. True when there was one. */
	bool RemoveExtension(const FString& SectionName);

	/** Find actor record by ID */
	FUWActorRecord* FindActor(const FString& ActorID);
	const FUWActorRecord* FindActor(const FString& ActorID) const;

	/** Generate a unique actor ID */
	FString GenerateActorID(const FString& Prefix = TEXT("Actor")) const;
};
