// Copyright NALWorlds Team. All Rights Reserved.

#include "Creator/UWWorldSerializer.h"
#include "Creator/UWWorldFormat.h"
#include "Creator/UWTemplateResolver.h"
#include "Primitives/UWPrimitive.h"
#include "EngineUtils.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Compression.h"
#include "Engine/Engine.h"
#include "UObject/UnrealType.h"
#include "UObject/EnumProperty.h"
#include "GameplayTagContainer.h"

// ============================================================================
// Property Filter
// ============================================================================

bool UUWWorldSerializer::ShouldSerializeProperty(FProperty* Prop)
{
	if (!Prop)
	{
		return false;
	}

	// Must be editor-visible (EditAnywhere / EditDefaultsOnly / EditInstanceOnly)
	if (!Prop->HasAnyPropertyFlags(CPF_Edit))
	{
		return false;
	}

	// Skip transient or deprecated properties
	if (Prop->HasAnyPropertyFlags(CPF_Transient | CPF_Deprecated))
	{
		return false;
	}

	// ConnectedPrimitives holds live in-world object refs that are managed exclusively by
	// the Document.Connections array (written by WorldToDocument, restored by DocumentToWorld
	// Phase 4 via AddConnection).  Serialising it into FUWActorRecord::Properties produces
	// dangling soft-object paths that point back into the *source* world; re-importing them
	// in DocumentToWorld Phase 2 (ApplyProperties) would then silently overwrite the
	// authoritative connection wiring.  Excluding the property removes the double-wiring
	// problem at the source without discarding any connection data.
	if (Prop->GetFName() == FName(TEXT("ConnectedPrimitives")))
	{
		return false;
	}

	return true;
}

// ============================================================================
// Property -> FUWPropertyValue
// ============================================================================

bool UUWWorldSerializer::PropertyToValue(FProperty* Prop, const void* ValuePtr, FUWPropertyValue& OutValue)
{
	if (!Prop || !ValuePtr)
	{
		return false;
	}

	// --- Bool ---
	if (const FBoolProperty* BoolProp = CastField<FBoolProperty>(Prop))
	{
		OutValue = FUWPropertyValue::FromBool(BoolProp->GetPropertyValue(ValuePtr));
		return true;
	}

	// --- Int ---
	if (const FIntProperty* IntProp = CastField<FIntProperty>(Prop))
	{
		OutValue = FUWPropertyValue::FromInt(IntProp->GetPropertyValue(ValuePtr));
		return true;
	}

	// --- Int64 (store as string to avoid truncation) ---
	if (const FInt64Property* Int64Prop = CastField<FInt64Property>(Prop))
	{
		const int64 Val = Int64Prop->GetPropertyValue(ValuePtr);
		OutValue.Type = TEXT("int");
		OutValue.StringValue = FString::Printf(TEXT("%lld"), Val);
		return true;
	}

	// --- Float ---
	if (const FFloatProperty* FloatProp = CastField<FFloatProperty>(Prop))
	{
		OutValue = FUWPropertyValue::FromFloat(FloatProp->GetPropertyValue(ValuePtr));
		return true;
	}

	// --- Double (downcast to float for storage) ---
	if (const FDoubleProperty* DoubleProp = CastField<FDoubleProperty>(Prop))
	{
		OutValue = FUWPropertyValue::FromFloat(static_cast<float>(DoubleProp->GetPropertyValue(ValuePtr)));
		return true;
	}

	// --- FString ---
	if (const FStrProperty* StrProp = CastField<FStrProperty>(Prop))
	{
		OutValue = FUWPropertyValue::FromString(StrProp->GetPropertyValue(ValuePtr));
		return true;
	}

	// --- FName ---
	if (const FNameProperty* NameProp = CastField<FNameProperty>(Prop))
	{
		OutValue = FUWPropertyValue::FromString(NameProp->GetPropertyValue(ValuePtr).ToString());
		OutValue.Type = TEXT("name");
		return true;
	}

	// --- FText ---
	if (const FTextProperty* TextProp = CastField<FTextProperty>(Prop))
	{
		OutValue = FUWPropertyValue::FromString(TextProp->GetPropertyValue(ValuePtr).ToString());
		OutValue.Type = TEXT("text");
		return true;
	}

	// --- Struct types ---
	if (const FStructProperty* StructProp = CastField<FStructProperty>(Prop))
	{
		const FName StructName = StructProp->Struct->GetFName();

		if (StructName == NAME_Vector)
		{
			OutValue = FUWPropertyValue::FromVector(*static_cast<const FVector*>(ValuePtr));
			return true;
		}
		if (StructName == NAME_Rotator)
		{
			OutValue = FUWPropertyValue::FromRotator(*static_cast<const FRotator*>(ValuePtr));
			return true;
		}
		if (StructName == TEXT("Color"))
		{
			const FColor& Color = *static_cast<const FColor*>(ValuePtr);
			OutValue = FUWPropertyValue::FromString(Color.ToHex());
			OutValue.Type = TEXT("color");
			return true;
		}
		if (StructName == TEXT("LinearColor"))
		{
			const FLinearColor& Color = *static_cast<const FLinearColor*>(ValuePtr);
			OutValue = FUWPropertyValue::FromString(Color.ToString());
			OutValue.Type = TEXT("linearColor");
			return true;
		}
		if (StructName == TEXT("GameplayTag"))
		{
			OutValue = FUWPropertyValue::FromTag(*static_cast<const FGameplayTag*>(ValuePtr));
			return true;
		}
		if (StructName == TEXT("GameplayTagContainer"))
		{
			const FGameplayTagContainer& Container = *static_cast<const FGameplayTagContainer*>(ValuePtr);
			TArray<FString> TagStrings;
			for (const FGameplayTag& Tag : Container)
			{
				TagStrings.Add(Tag.GetTagName().ToString());
			}
			OutValue.Type = TEXT("tagContainer");
			OutValue.StringValue = FString::Join(TagStrings, TEXT(","));
			return true;
		}

		// Generic struct fallback — use UE's built-in text export
		FString ExportedText;
		Prop->ExportText_Direct(ExportedText, ValuePtr, ValuePtr, nullptr, 0);
		OutValue.Type = TEXT("struct");
		OutValue.StringValue = ExportedText;
		return true;
	}

	// --- Enum ---
	if (const FEnumProperty* EnumProp = CastField<FEnumProperty>(Prop))
	{
		const FNumericProperty* UnderlyingProp = EnumProp->GetUnderlyingProperty();
		const int64 EnumValue = UnderlyingProp->GetSignedIntPropertyValue(ValuePtr);
		const FString EnumName = EnumProp->GetEnum()->GetNameStringByValue(EnumValue);
		OutValue = FUWPropertyValue::FromString(EnumName);
		OutValue.Type = TEXT("enum");
		return true;
	}

	// --- Byte enum (legacy UE enum pattern) ---
	if (const FByteProperty* ByteProp = CastField<FByteProperty>(Prop))
	{
		if (ByteProp->Enum)
		{
			const uint8 ByteVal = ByteProp->GetPropertyValue(ValuePtr);
			const FString EnumName = ByteProp->Enum->GetNameStringByValue(static_cast<int64>(ByteVal));
			OutValue = FUWPropertyValue::FromString(EnumName);
			OutValue.Type = TEXT("enum");
			return true;
		}
		// Plain byte — treat as int
		OutValue = FUWPropertyValue::FromInt(static_cast<int32>(ByteProp->GetPropertyValue(ValuePtr)));
		return true;
	}

	// --- Object reference ---
	if (const FObjectProperty* ObjProp = CastField<FObjectProperty>(Prop))
	{
		const UObject* Object = ObjProp->GetObjectPropertyValue(ValuePtr);
		OutValue = FUWPropertyValue::FromClass(Object ? Object->GetPathName() : TEXT(""));
		OutValue.Type = TEXT("object");
		return true;
	}

	// --- Soft object reference ---
	if (const FSoftObjectProperty* SoftObjProp = CastField<FSoftObjectProperty>(Prop))
	{
		const FSoftObjectPtr& SoftPtr = *static_cast<const FSoftObjectPtr*>(ValuePtr);
		OutValue = FUWPropertyValue::FromClass(SoftPtr.ToString());
		OutValue.Type = TEXT("object");
		return true;
	}

	// --- Soft class reference ---
	if (CastField<FSoftClassProperty>(Prop))
	{
		const FSoftObjectPtr& SoftPtr = *static_cast<const FSoftObjectPtr*>(ValuePtr);
		OutValue = FUWPropertyValue::FromClass(SoftPtr.ToString());
		return true;
	}

	// --- Class reference ---
	if (const FClassProperty* ClassProp = CastField<FClassProperty>(Prop))
	{
		const UClass* Class = Cast<UClass>(ClassProp->GetObjectPropertyValue(ValuePtr));
		OutValue = FUWPropertyValue::FromClass(Class ? Class->GetPathName() : TEXT(""));
		return true;
	}

	// --- Generic fallback via ExportText ---
	FString ExportedText;
	Prop->ExportText_Direct(ExportedText, ValuePtr, ValuePtr, nullptr, 0);
	OutValue.Type = TEXT("string");
	OutValue.StringValue = ExportedText;
	return true;
}

// ============================================================================
// FUWPropertyValue -> Property
// ============================================================================

bool UUWWorldSerializer::ValueToProperty(FProperty* Prop, void* ValuePtr, const FUWPropertyValue& Value)
{
	if (!Prop || !ValuePtr)
	{
		return false;
	}

	// --- Bool ---
	if (FBoolProperty* BoolProp = CastField<FBoolProperty>(Prop))
	{
		BoolProp->SetPropertyValue(ValuePtr, Value.GetBool());
		return true;
	}

	// --- Int ---
	if (FIntProperty* IntProp = CastField<FIntProperty>(Prop))
	{
		IntProp->SetPropertyValue(ValuePtr, Value.GetInt());
		return true;
	}

	// --- Int64 ---
	if (FInt64Property* Int64Prop = CastField<FInt64Property>(Prop))
	{
		Int64Prop->SetPropertyValue(ValuePtr, FCString::Atoi64(*Value.StringValue));
		return true;
	}

	// --- Float ---
	if (FFloatProperty* FloatProp = CastField<FFloatProperty>(Prop))
	{
		FloatProp->SetPropertyValue(ValuePtr, Value.GetFloat());
		return true;
	}

	// --- Double ---
	if (FDoubleProperty* DoubleProp = CastField<FDoubleProperty>(Prop))
	{
		DoubleProp->SetPropertyValue(ValuePtr, static_cast<double>(Value.GetFloat()));
		return true;
	}

	// --- FString ---
	if (FStrProperty* StrProp = CastField<FStrProperty>(Prop))
	{
		StrProp->SetPropertyValue(ValuePtr, Value.GetString());
		return true;
	}

	// --- FName ---
	if (FNameProperty* NameProp = CastField<FNameProperty>(Prop))
	{
		NameProp->SetPropertyValue(ValuePtr, FName(*Value.GetString()));
		return true;
	}

	// --- FText ---
	if (FTextProperty* TextProp = CastField<FTextProperty>(Prop))
	{
		TextProp->SetPropertyValue(ValuePtr, FText::FromString(Value.GetString()));
		return true;
	}

	// --- Struct types ---
	if (const FStructProperty* StructProp = CastField<FStructProperty>(Prop))
	{
		const FName StructName = StructProp->Struct->GetFName();

		if (StructName == NAME_Vector)
		{
			*static_cast<FVector*>(ValuePtr) = Value.GetVector();
			return true;
		}
		if (StructName == NAME_Rotator)
		{
			*static_cast<FRotator*>(ValuePtr) = Value.GetRotator();
			return true;
		}
		if (StructName == TEXT("Color"))
		{
			FColor& Color = *static_cast<FColor*>(ValuePtr);
			Color = FColor::FromHex(Value.GetString());
			return true;
		}
		if (StructName == TEXT("LinearColor"))
		{
			FLinearColor& Color = *static_cast<FLinearColor*>(ValuePtr);
			Color.InitFromString(Value.GetString());
			return true;
		}
		if (StructName == TEXT("GameplayTag"))
		{
			*static_cast<FGameplayTag*>(ValuePtr) = Value.GetTag();
			return true;
		}
		if (StructName == TEXT("GameplayTagContainer"))
		{
			FGameplayTagContainer& Container = *static_cast<FGameplayTagContainer*>(ValuePtr);
			Container.Reset();
			TArray<FString> TagStrings;
			Value.StringValue.ParseIntoArray(TagStrings, TEXT(","), true);
			for (const FString& TagStr : TagStrings)
			{
				const FString Trimmed = TagStr.TrimStartAndEnd();
				if (!Trimmed.IsEmpty())
				{
					Container.AddTag(FGameplayTag::RequestGameplayTag(FName(*Trimmed), false));
				}
			}
			return true;
		}

		// Generic struct fallback — use UE's built-in text import
		Prop->ImportText_Direct(*Value.GetString(), ValuePtr, nullptr, 0);
		return true;
	}

	// --- Enum ---
	if (CastField<FEnumProperty>(Prop))
	{
		Prop->ImportText_Direct(*Value.GetString(), ValuePtr, nullptr, 0);
		return true;
	}

	// --- Byte enum ---
	if (const FByteProperty* ByteProp = CastField<FByteProperty>(Prop))
	{
		if (ByteProp->Enum)
		{
			Prop->ImportText_Direct(*Value.GetString(), ValuePtr, nullptr, 0);
			return true;
		}
		ByteProp->SetPropertyValue(ValuePtr, static_cast<uint8>(Value.GetInt()));
		return true;
	}

	// --- Object reference ---
	if (FObjectProperty* ObjProp = CastField<FObjectProperty>(Prop))
	{
		const FString& Path = Value.StringValue;
		if (Path.IsEmpty())
		{
			ObjProp->SetObjectPropertyValue(ValuePtr, nullptr);
		}
		else
		{
			UObject* LoadedObj = StaticLoadObject(ObjProp->PropertyClass, nullptr, *Path);
			ObjProp->SetObjectPropertyValue(ValuePtr, LoadedObj);
		}
		return true;
	}

	// --- Soft object reference ---
	if (CastField<FSoftObjectProperty>(Prop))
	{
		FSoftObjectPtr& SoftPtr = *static_cast<FSoftObjectPtr*>(ValuePtr);
		SoftPtr = FSoftObjectPath(Value.StringValue);
		return true;
	}

	// --- Soft class / Class reference ---
	if (CastField<FSoftClassProperty>(Prop) || CastField<FClassProperty>(Prop))
	{
		Prop->ImportText_Direct(*Value.StringValue, ValuePtr, nullptr, 0);
		return true;
	}

	// --- Generic fallback ---
	Prop->ImportText_Direct(*Value.StringValue, ValuePtr, nullptr, 0);
	return true;
}

// ============================================================================
// Extract All Serializable Properties
// ============================================================================

TMap<FString, FUWPropertyValue> UUWWorldSerializer::ExtractProperties(UObject* Object)
{
	TMap<FString, FUWPropertyValue> Result;

	if (!Object)
	{
		return Result;
	}

	for (TFieldIterator<FProperty> It(Object->GetClass()); It; ++It)
	{
		FProperty* Prop = *It;
		if (!ShouldSerializeProperty(Prop))
		{
			continue;
		}

		const void* ValuePtr = Prop->ContainerPtrToValuePtr<void>(Object);
		FUWPropertyValue Value;
		if (PropertyToValue(Prop, ValuePtr, Value))
		{
			Result.Add(Prop->GetName(), Value);
		}
	}

	return Result;
}

// ============================================================================
// Apply Property Map to Object
// ============================================================================

void UUWWorldSerializer::ApplyProperties(UObject* Object, const TMap<FString, FUWPropertyValue>& Properties)
{
	if (!Object)
	{
		return;
	}

	UClass* Class = Object->GetClass();
	for (const auto& Pair : Properties)
	{
		FProperty* Prop = Class->FindPropertyByName(FName(*Pair.Key));
		if (!Prop)
		{
			UE_LOG(LogTemp, Warning, TEXT("UWWorldSerializer: Property '%s' not found on class '%s'"),
				*Pair.Key, *Class->GetName());
			continue;
		}

		void* ValuePtr = Prop->ContainerPtrToValuePtr<void>(Object);
		if (!ValueToProperty(Prop, ValuePtr, Pair.Value))
		{
			UE_LOG(LogTemp, Warning, TEXT("UWWorldSerializer: Failed to apply property '%s' on '%s'"),
				*Pair.Key, *Object->GetName());
		}
	}
}

// ============================================================================
// Actor -> Record
// ============================================================================

FUWActorRecord UUWWorldSerializer::ActorToRecord(AActor* Actor)
{
	FUWActorRecord Record;

	if (!Actor)
	{
		return Record;
	}

	Record.ActorID = Actor->GetActorNameOrLabel();
	Record.DisplayName = Actor->GetActorNameOrLabel();
	Record.ClassPath = Actor->GetClass()->GetPathName();
	Record.Location = Actor->GetActorLocation();
	Record.Rotation = Actor->GetActorRotation();
	Record.Scale = Actor->GetActorScale3D();
	Record.Properties = ExtractProperties(Actor);

	// Extract folder path for editor organization
#if WITH_EDITOR
	Record.FolderPath = Actor->GetFolderPath().ToString();
#endif

	// Primitive-specific overrides
	if (const AUWPrimitive* Primitive = Cast<AUWPrimitive>(Actor))
	{
		Record.Tags = Primitive->PrimitiveTags;
		Record.ActorID = Primitive->PrimitiveID.ToString();
		Record.DisplayName = Primitive->DisplayName.ToString();
	}

	// Serialize components
	TInlineComponentArray<UActorComponent*> Components;
	Actor->GetComponents(Components);
	for (UActorComponent* Component : Components)
	{
		// Skip default subobjects — only serialize added/modified components
		if (Component->CreationMethod == EComponentCreationMethod::Native)
		{
			continue;
		}

		FUWComponentRecord CompRecord;
		CompRecord.ComponentName = Component->GetName();
		CompRecord.ComponentClass = Component->GetClass()->GetPathName();
		CompRecord.Properties = ExtractProperties(Component);
		Record.Components.Add(CompRecord);
	}

	return Record;
}

// ============================================================================
// Schema Evolution & Logical Primitive Type Aliases
// ============================================================================

static const TMap<FString, FString>& GetLogicalAliasMap()
{
	static const TMap<FString, FString> AliasToClassPath = {
		{ TEXT("uw:switch"),          TEXT("/Script/UWObjects.UWSwitch") },
		{ TEXT("uw:door"),            TEXT("/Script/UWObjects.UWDoor") },
		{ TEXT("uw:platform"),        TEXT("/Script/UWObjects.UWPlatform") },
		{ TEXT("uw:pressure_plate"),  TEXT("/Script/UWObjects.UWPressurePlate") },
		{ TEXT("uw:zone"),            TEXT("/Script/UWObjects.UWZone") },
		{ TEXT("uw:logic_gate"),      TEXT("/Script/UWObjects.UWLogicGate") },
		{ TEXT("uw:counter"),         TEXT("/Script/UWObjects.UWCounter") },
		{ TEXT("uw:timer"),           TEXT("/Script/UWObjects.UWTimer") },
		{ TEXT("uw:teleporter"),      TEXT("/Script/UWObjects.UWTeleporter") },
		{ TEXT("uw:pickup"),          TEXT("/Script/UWObjects.UWPickup") },
		{ TEXT("uw:spawner"),         TEXT("/Script/UWObjects.UWSpawner") },
		{ TEXT("uw:bounce_pad"),      TEXT("/Script/UWObjects.UWBouncePad") },
		{ TEXT("uw:conveyor_belt"),   TEXT("/Script/UWObjects.UWConveyorBelt") },
		{ TEXT("uw:laser_emitter"),   TEXT("/Script/UWObjects.UWLaserEmitter") },
		{ TEXT("uw:destructible"),    TEXT("/Script/UWObjects.UWDestructibleObject") },
		{ TEXT("uw:effect_volume"),   TEXT("/Script/UWObjects.UWEffectVolume") },
		{ TEXT("uw:sequence_lock"),   TEXT("/Script/UWObjects.UWSequenceLock") },
		{ TEXT("uw:ball"),            TEXT("/Script/UWObjects.UWBall") },
		{ TEXT("uw:chest"),           TEXT("/Script/UWObjects.UWChest") },
		{ TEXT("uw:checkpoint"),      TEXT("/Script/UWObjects.UWCheckpoint") },
		{ TEXT("uw:water"),           TEXT("/Script/UWObjects.UWWater") },
		{ TEXT("uw:campfire"),        TEXT("/Script/UWGameplay.UWCampfire") },
		{ TEXT("uw:processor"),       TEXT("/Script/UWProcessor.UWProcessorActor") },
	};
	return AliasToClassPath;
}

FString UUWWorldSerializer::ResolveClassPath(const FString& ClassPathOrAlias)
{
	if (ClassPathOrAlias.IsEmpty())
	{
		return ClassPathOrAlias;
	}

	// 1. Logical alias lookup (case-insensitive via lowercased key)
	if (ClassPathOrAlias.StartsWith(TEXT("uw:"), ESearchCase::IgnoreCase))
	{
		const FString LowerKey = ClassPathOrAlias.ToLower();
		if (const FString* Resolved = GetLogicalAliasMap().Find(LowerKey))
		{
			return *Resolved;
		}
	}

	// 2. Legacy module redirect: pre-split /Script/UEWorldsGameplay.* -> /Script/UWObjects.*
	static const FString LegacyPrefix = TEXT("/Script/UEWorldsGameplay.");
	if (ClassPathOrAlias.StartsWith(LegacyPrefix))
	{
		return TEXT("/Script/UWObjects.") + ClassPathOrAlias.RightChop(LegacyPrefix.Len());
	}

	return ClassPathOrAlias;
}

FString UUWWorldSerializer::GetLogicalAliasForClassPath(const FString& ClassPath)
{
	if (ClassPath.IsEmpty())
	{
		return FString();
	}

	for (const TPair<FString, FString>& Pair : GetLogicalAliasMap())
	{
		if (Pair.Value.Equals(ClassPath, ESearchCase::IgnoreCase))
		{
			return Pair.Key;
		}
	}
	return FString();
}

TMap<FString, FString> UUWWorldSerializer::GetAllLogicalAliases()
{
	return GetLogicalAliasMap();
}

bool UUWWorldSerializer::MigrateDocument(FUWWorldDocument& Document)
{
	bool bModified = false;

	if (Document.Metadata.SchemaVersion < UWWorldFormat::CURRENT_SCHEMA_VERSION)
	{
		// v0/v1 -> v2: normalize legacy /Script/UEWorldsGameplay.* paths & stamp SchemaVersion
		for (FUWActorRecord& Actor : Document.Actors)
		{
			if (Actor.ClassPath.StartsWith(TEXT("/Script/UEWorldsGameplay.")))
			{
				Actor.ClassPath = ResolveClassPath(Actor.ClassPath);
				bModified = true;
			}
		}

		Document.Metadata.SchemaVersion = UWWorldFormat::CURRENT_SCHEMA_VERSION;
		bModified = true;
	}

	return bModified;
}

// ============================================================================
// Record -> Actor
// ============================================================================

AActor* UUWWorldSerializer::RecordToActor(UWorld* World, const FUWActorRecord& Record)
{
	if (!World)
	{
		UE_LOG(LogTemp, Error, TEXT("UWWorldSerializer::RecordToActor — null World"));
		return nullptr;
	}

	const FString ResolvedClassPath = ResolveClassPath(Record.ClassPath);
	UClass* ActorClass = StaticLoadClass(AActor::StaticClass(), nullptr, *ResolvedClassPath);
	if (!ActorClass)
	{
		UE_LOG(LogTemp, Error, TEXT("UWWorldSerializer::RecordToActor — failed to load class '%s' (resolved: '%s')"),
			*Record.ClassPath, *ResolvedClassPath);
		return nullptr;
	}

	FTransform SpawnTransform;
	SpawnTransform.SetLocation(Record.Location);
	SpawnTransform.SetRotation(FQuat(Record.Rotation));
	SpawnTransform.SetScale3D(Record.Scale);

	AActor* Actor = World->SpawnActorDeferred<AActor>(ActorClass, SpawnTransform);
	if (!Actor)
	{
		UE_LOG(LogTemp, Error, TEXT("UWWorldSerializer::RecordToActor — SpawnActorDeferred failed for '%s'"),
			*Record.ClassPath);
		return nullptr;
	}

	// Apply property overrides before finishing spawn
	ApplyProperties(Actor, Record.Properties);

	// Set primitive-specific fields
	if (AUWPrimitive* Primitive = Cast<AUWPrimitive>(Actor))
	{
		Primitive->PrimitiveID = FName(*Record.ActorID);
		Primitive->PrimitiveTags = Record.Tags;
		if (!Record.DisplayName.IsEmpty())
		{
			Primitive->DisplayName = FText::FromString(Record.DisplayName);
		}
	}

	// Set actor label for editor identification
#if WITH_EDITOR
	Actor->SetActorLabel(Record.DisplayName.IsEmpty() ? Record.ActorID : Record.DisplayName);

	// Set folder path for editor organization
	if (!Record.FolderPath.IsEmpty())
	{
		Actor->SetFolderPath(FName(*Record.FolderPath));
	}
#endif

	Actor->FinishSpawning(SpawnTransform);

	// Spawn additional components from record
	for (const FUWComponentRecord& CompRecord : Record.Components)
	{
		UClass* CompClass = StaticLoadClass(UActorComponent::StaticClass(), nullptr, *CompRecord.ComponentClass);
		if (!CompClass)
		{
			UE_LOG(LogTemp, Warning, TEXT("UWWorldSerializer: Failed to load component class '%s'"),
				*CompRecord.ComponentClass);
			continue;
		}

		UActorComponent* NewComp = NewObject<UActorComponent>(Actor, CompClass, FName(*CompRecord.ComponentName));
		if (NewComp)
		{
			ApplyProperties(NewComp, CompRecord.Properties);

			// If it's a scene component, attach it to the root
			if (USceneComponent* SceneComp = Cast<USceneComponent>(NewComp))
			{
				SceneComp->SetupAttachment(Actor->GetRootComponent());
			}

			NewComp->RegisterComponent();
		}
	}

	return Actor;
}

// ============================================================================
// World -> Document
// ============================================================================

FUWWorldDocument UUWWorldSerializer::WorldToDocument(const UObject* WorldContextObject)
{
	FUWWorldDocument Document;

	UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	if (!World)
	{
		UE_LOG(LogTemp, Error, TEXT("UWWorldSerializer::WorldToDocument — failed to get world from context object"));
		return Document;
	}

	// Populate metadata
	Document.Metadata.WorldName = World->GetMapName();
	Document.Metadata.CreatedAt = FDateTime::UtcNow().ToIso8601();
	Document.Metadata.ModifiedAt = Document.Metadata.CreatedAt;
	Document.Metadata.FormatVersion = 1;
	Document.Metadata.SchemaVersion = UWWorldFormat::CURRENT_SCHEMA_VERSION;

	// Serialize all relevant actors
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;

		// Skip transient actors (preview actors, editor helpers, etc.)
		if (Actor->HasAnyFlags(RF_Transient))
		{
			continue;
		}

		// Serialize UWPrimitive subclasses and any labeled actor
		const bool bIsPrimitive = Actor->IsA<AUWPrimitive>();
		const bool bHasLabel = !Actor->GetActorNameOrLabel().IsEmpty();
		if (bIsPrimitive || bHasLabel)
		{
			Document.Actors.Add(ActorToRecord(Actor));
		}
	}

	// Extract connections from primitives
	for (TActorIterator<AUWPrimitive> It(World); It; ++It)
	{
		const AUWPrimitive* Source = *It;
		for (const AUWPrimitive* Target : Source->ConnectedPrimitives)
		{
			if (Target)
			{
				FUWConnectionRecord Conn;
				Conn.SourceActorID = Source->PrimitiveID.ToString();
				Conn.TargetActorID = Target->PrimitiveID.ToString();
				Conn.SignalName = TEXT("Default");
				Document.Connections.Add(Conn);
			}
		}
	}

	// Compute SpawnPriority: find spawn location, then set distance for each actor
	FVector SpawnLocation = FVector::ZeroVector;
	bool bFoundSpawn = false;
	for (const FUWActorRecord& Record : Document.Actors)
	{
		if (Record.ClassPath.Contains(TEXT("PlayerStart")))
		{
			SpawnLocation = Record.Location;
			bFoundSpawn = true;
			break;
		}
	}
	if (bFoundSpawn)
	{
		for (FUWActorRecord& Record : Document.Actors)
		{
			Record.SpawnPriority = FVector::Dist(Record.Location, SpawnLocation);
		}
		// Sort nearest-first for progressive loading
		Document.Actors.Sort([](const FUWActorRecord& A, const FUWActorRecord& B) {
			return A.SpawnPriority < B.SpawnPriority;
		});
	}

	UE_LOG(LogTemp, Log, TEXT("UWWorldSerializer: Serialized %d actors and %d connections from world '%s'"),
		Document.Actors.Num(), Document.Connections.Num(), *Document.Metadata.WorldName);

	return Document;
}

// ============================================================================
// Document -> World
// ============================================================================

bool UUWWorldSerializer::DocumentToWorld(const UObject* WorldContextObject, const FUWWorldDocument& Document)
{
	UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	if (!World)
	{
		UE_LOG(LogTemp, Error, TEXT("UWWorldSerializer::DocumentToWorld — failed to get world from context object"));
		return false;
	}

	// Phase 1: Destroy existing managed primitives so we start fresh
	TArray<AActor*> ActorsToDestroy;
	for (TActorIterator<AUWPrimitive> It(World); It; ++It)
	{
		ActorsToDestroy.Add(*It);
	}
	for (AActor* Actor : ActorsToDestroy)
	{
		Actor->Destroy();
	}

	// Phase 2: Spawn actors from records, building ID -> Actor lookup
	TMap<FString, AActor*> SpawnedActors;
	SpawnedActors.Reserve(Document.Actors.Num());

	for (const FUWActorRecord& Record : Document.Actors)
	{
		AActor* SpawnedActor = RecordToActor(World, Record);
		if (SpawnedActor)
		{
			SpawnedActors.Add(Record.ActorID, SpawnedActor);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("UWWorldSerializer: Failed to spawn actor '%s' (class: %s)"),
				*Record.ActorID, *Record.ClassPath);
		}
	}

	// Phase 3: Re-establish parent-child attachments
	for (const FUWActorRecord& Record : Document.Actors)
	{
		if (Record.ParentActorID.IsEmpty())
		{
			continue;
		}

		AActor** ChildPtr = SpawnedActors.Find(Record.ActorID);
		AActor** ParentPtr = SpawnedActors.Find(Record.ParentActorID);
		if (ChildPtr && ParentPtr && *ChildPtr && *ParentPtr)
		{
			(*ChildPtr)->AttachToActor(*ParentPtr, FAttachmentTransformRules::KeepWorldTransform);
		}
	}

	// Phase 4: Re-establish primitive connections
	for (const FUWConnectionRecord& Conn : Document.Connections)
	{
		AActor** SourcePtr = SpawnedActors.Find(Conn.SourceActorID);
		AActor** TargetPtr = SpawnedActors.Find(Conn.TargetActorID);
		if (!SourcePtr || !TargetPtr || !*SourcePtr || !*TargetPtr)
		{
			UE_LOG(LogTemp, Warning, TEXT("UWWorldSerializer: Connection '%s' -> '%s' references missing actor(s)"),
				*Conn.SourceActorID, *Conn.TargetActorID);
			continue;
		}

		AUWPrimitive* SourcePrim = Cast<AUWPrimitive>(*SourcePtr);
		AUWPrimitive* TargetPrim = Cast<AUWPrimitive>(*TargetPtr);
		if (SourcePrim && TargetPrim)
		{
			SourcePrim->AddConnection(TargetPrim);
		}
	}

	UE_LOG(LogTemp, Log, TEXT("UWWorldSerializer: Loaded %d actors and %d connections into world"),
		SpawnedActors.Num(), Document.Connections.Num());

	return true;
}

// ============================================================================
// Document <-> JSON String
// ============================================================================

FString UUWWorldSerializer::DocumentToJson(const FUWWorldDocument& Document)
{
	FString JsonString;
	if (!FJsonObjectConverter::UStructToJsonObjectString(Document, JsonString, 0, 0))
	{
		UE_LOG(LogTemp, Error, TEXT("UWWorldSerializer::DocumentToJson — failed to convert document to JSON"));
		return FString();
	}
	return JsonString;
}

bool UUWWorldSerializer::JsonToDocument(const FString& JsonString, FUWWorldDocument& OutDocument)
{
	if (JsonString.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("UWWorldSerializer::JsonToDocument — empty JSON string"));
		return false;
	}

	if (!FJsonObjectConverter::JsonObjectStringToUStruct(JsonString, &OutDocument, 0, 0))
	{
		UE_LOG(LogTemp, Error, TEXT("UWWorldSerializer::JsonToDocument — failed to parse JSON to document"));
		return false;
	}

	// Run deterministic schema migration (e.g. v0/v1 legacy paths -> v2)
	MigrateDocument(OutDocument);

	// Resolve template inheritance (CDDA-style modifiers) before returning
	FUWTemplateResolver::ResolveAll(OutDocument);

	return true;
}

// ============================================================================
// Document <-> Binary Buffer
// ============================================================================

bool UUWWorldSerializer::DocumentToBuffer(const FUWWorldDocument& Document, TArray<uint8>& OutBuffer)
{
	// Serialize to JSON UTF-8 first
	const FString JsonString = DocumentToJson(Document);
	if (JsonString.IsEmpty())
	{
		return false;
	}

	FTCHARToUTF8 Utf8(*JsonString);
	const int32 UncompressedSize = Utf8.Length();

	// Try Oodle compression
	int32 CompressedBound = FCompression::CompressMemoryBound(NAME_Oodle, UncompressedSize);
	TArray<uint8> CompressedData;
	CompressedData.SetNumUninitialized(CompressedBound);
	int32 CompressedSize = CompressedBound;

	const bool bCompressed = FCompression::CompressMemory(
		NAME_Oodle,
		CompressedData.GetData(), CompressedSize,
		reinterpret_cast<const uint8*>(Utf8.Get()), UncompressedSize);

	if (bCompressed)
	{
		CompressedData.SetNum(CompressedSize);
	}

	// Choose payload: compressed if it actually saves space, otherwise raw
	const bool bUseCompression = bCompressed && CompressedSize < UncompressedSize;
	const TArray<uint8>* PayloadPtr = nullptr;
	TArray<uint8> RawPayload;

	if (bUseCompression)
	{
		PayloadPtr = &CompressedData;
	}
	else
	{
		RawPayload.SetNumUninitialized(UncompressedSize);
		FMemory::Memcpy(RawPayload.GetData(), Utf8.Get(), UncompressedSize);
		PayloadPtr = &RawPayload;
	}

	// Build output: header + payload
	OutBuffer.SetNumUninitialized(UWWorldFormat::HEADER_SIZE + PayloadPtr->Num());
	uint8* Dest = OutBuffer.GetData();

	// Magic
	FMemory::Memcpy(Dest, UWWorldFormat::MAGIC, UWWorldFormat::MAGIC_SIZE);
	// Version
	Dest[4] = UWWorldFormat::FORMAT_VERSION;
	// Compression type
	Dest[5] = bUseCompression ? UWWorldFormat::COMPRESSION_OODLE : UWWorldFormat::COMPRESSION_NONE;
	// Uncompressed size (little-endian uint32)
	const uint32 USize = static_cast<uint32>(UncompressedSize);
	FMemory::Memcpy(Dest + 6, &USize, sizeof(uint32));
	// Payload
	FMemory::Memcpy(Dest + UWWorldFormat::HEADER_SIZE, PayloadPtr->GetData(), PayloadPtr->Num());

	return true;
}

bool UUWWorldSerializer::BufferToDocument(const TArray<uint8>& Buffer, FUWWorldDocument& OutDocument)
{
	if (Buffer.Num() == 0)
	{
		UE_LOG(LogTemp, Error, TEXT("UWWorldSerializer::BufferToDocument — empty buffer"));
		return false;
	}

	// Auto-detect: UWLD binary or legacy JSON
	const bool bIsBinaryFormat = Buffer.Num() >= UWWorldFormat::HEADER_SIZE
		&& FMemory::Memcmp(Buffer.GetData(), UWWorldFormat::MAGIC, UWWorldFormat::MAGIC_SIZE) == 0;

	if (!bIsBinaryFormat)
	{
		// Legacy JSON: convert bytes to FString and parse
		FUTF8ToTCHAR Converter(reinterpret_cast<const ANSICHAR*>(Buffer.GetData()), Buffer.Num());
		const FString JsonString(Converter.Length(), Converter.Get());
		return JsonToDocument(JsonString, OutDocument);
	}

	// Binary format: read header
	const uint8* Src = Buffer.GetData();
	const uint8 Version = Src[4];
	const uint8 Compression = Src[5];
	uint32 UncompressedSize = 0;
	FMemory::Memcpy(&UncompressedSize, Src + 6, sizeof(uint32));

	if (Version > UWWorldFormat::FORMAT_VERSION)
	{
		UE_LOG(LogTemp, Error, TEXT("UWWorldSerializer::BufferToDocument — unsupported format version %d"), Version);
		return false;
	}

	const int32 PayloadSize = Buffer.Num() - UWWorldFormat::HEADER_SIZE;
	const uint8* PayloadData = Src + UWWorldFormat::HEADER_SIZE;

	TArray<uint8> JsonUtf8;

	if (Compression == UWWorldFormat::COMPRESSION_NONE)
	{
		JsonUtf8.SetNumUninitialized(PayloadSize);
		FMemory::Memcpy(JsonUtf8.GetData(), PayloadData, PayloadSize);
	}
	else if (Compression == UWWorldFormat::COMPRESSION_OODLE)
	{
		JsonUtf8.SetNumUninitialized(UncompressedSize);
		if (!FCompression::UncompressMemory(
				NAME_Oodle,
				JsonUtf8.GetData(), static_cast<int32>(UncompressedSize),
				PayloadData, PayloadSize))
		{
			UE_LOG(LogTemp, Error, TEXT("UWWorldSerializer::BufferToDocument — decompression failed"));
			return false;
		}
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("UWWorldSerializer::BufferToDocument — unknown compression type %d"), Compression);
		return false;
	}

	// Parse JSON from UTF-8 bytes
	FUTF8ToTCHAR Converter(reinterpret_cast<const ANSICHAR*>(JsonUtf8.GetData()), JsonUtf8.Num());
	const FString JsonString(Converter.Length(), Converter.Get());
	return JsonToDocument(JsonString, OutDocument);
}

// ============================================================================
// Document <-> File
// ============================================================================

bool UUWWorldSerializer::SaveDocumentToFile(const FUWWorldDocument& Document, const FString& FilePath)
{
	TArray<uint8> Buffer;
	if (!DocumentToBuffer(Document, Buffer))
	{
		UE_LOG(LogTemp, Error, TEXT("UWWorldSerializer::SaveDocumentToFile — failed to serialize document"));
		return false;
	}

	if (!FFileHelper::SaveArrayToFile(Buffer, *FilePath))
	{
		UE_LOG(LogTemp, Error, TEXT("UWWorldSerializer::SaveDocumentToFile — failed to write to '%s'"), *FilePath);
		return false;
	}

	UE_LOG(LogTemp, Log, TEXT("UWWorldSerializer: Saved document to '%s' (%d bytes, compressed from JSON)"),
		*FilePath, Buffer.Num());
	return true;
}

bool UUWWorldSerializer::LoadDocumentFromFile(const FString& FilePath, FUWWorldDocument& OutDocument)
{
	TArray<uint8> FileData;
	if (!FFileHelper::LoadFileToArray(FileData, *FilePath))
	{
		UE_LOG(LogTemp, Error, TEXT("UWWorldSerializer::LoadDocumentFromFile — failed to read '%s'"), *FilePath);
		return false;
	}

	if (!BufferToDocument(FileData, OutDocument))
	{
		UE_LOG(LogTemp, Error, TEXT("UWWorldSerializer::LoadDocumentFromFile — failed to parse '%s'"), *FilePath);
		return false;
	}

	UE_LOG(LogTemp, Log, TEXT("UWWorldSerializer: Loaded document from '%s' (%d actors)"),
		*FilePath, OutDocument.Actors.Num());
	return true;
}
