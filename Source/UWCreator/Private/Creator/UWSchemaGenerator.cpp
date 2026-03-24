// Copyright NALWorlds Team. All Rights Reserved.

#include "Creator/UWSchemaGenerator.h"
#include "Primitives/UWPrimitive.h"
#include "GameplayTagsManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UObject/UObjectIterator.h"

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static FString JsonObjToString(const TSharedPtr<FJsonObject>& Obj)
{
	FString Output;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Output);
	FJsonSerializer::Serialize(Obj.ToSharedRef(), Writer);
	return Output;
}

static FString JsonArrayToString(const TArray<TSharedPtr<FJsonValue>>& Arr)
{
	FString Output;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Output);
	FJsonSerializer::Serialize(Arr, Writer);
	return Output;
}

// ---------------------------------------------------------------------------
// IsSpawnableUWClass
// ---------------------------------------------------------------------------

bool UUWSchemaGenerator::IsSpawnableUWClass(UClass* Class)
{
	if (!Class)
	{
		return false;
	}

	if (!Class->IsChildOf(AUWPrimitive::StaticClass()))
	{
		return false;
	}

	if (Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists))
	{
		return false;
	}

	return true;
}

// ---------------------------------------------------------------------------
// GetPropertyTypeName
// ---------------------------------------------------------------------------

FString UUWSchemaGenerator::GetPropertyTypeName(FProperty* Prop)
{
	if (!Prop)
	{
		return TEXT("unknown");
	}

	if (CastField<FBoolProperty>(Prop))
	{
		return TEXT("boolean");
	}
	if (CastField<FIntProperty>(Prop) || CastField<FInt64Property>(Prop))
	{
		return TEXT("integer");
	}
	if (CastField<FFloatProperty>(Prop) || CastField<FDoubleProperty>(Prop))
	{
		return TEXT("number");
	}
	if (CastField<FStrProperty>(Prop) || CastField<FNameProperty>(Prop) || CastField<FTextProperty>(Prop))
	{
		return TEXT("string");
	}

	if (const FStructProperty* StructProp = CastField<FStructProperty>(Prop))
	{
		UScriptStruct* Struct = StructProp->Struct;
		if (Struct)
		{
			FName StructName = Struct->GetFName();
			if (StructName == NAME_Vector || StructName == TEXT("Vector3d"))
			{
				return TEXT("vector3");
			}
			if (StructName == NAME_Rotator)
			{
				return TEXT("rotator");
			}
			if (StructName == NAME_Color)
			{
				return TEXT("color");
			}
			if (StructName == NAME_LinearColor)
			{
				return TEXT("linearColor");
			}
			if (StructName == TEXT("GameplayTag"))
			{
				return TEXT("tag");
			}
			if (StructName == TEXT("GameplayTagContainer"))
			{
				return TEXT("tagContainer");
			}
			if (StructName == TEXT("SoftClassPath"))
			{
				return TEXT("softPath");
			}
			if (StructName == TEXT("SoftObjectPath"))
			{
				return TEXT("softPath");
			}
			return Struct->GetName();
		}
	}

	if (const FObjectProperty* ObjProp = CastField<FObjectProperty>(Prop))
	{
		UClass* PropClass = ObjProp->PropertyClass;
		return FString::Printf(TEXT("object:%s"), PropClass ? *PropClass->GetName() : TEXT("UObject"));
	}

	if (const FEnumProperty* EnumProp = CastField<FEnumProperty>(Prop))
	{
		UEnum* Enum = EnumProp->GetEnum();
		return FString::Printf(TEXT("enum:%s"), Enum ? *Enum->GetName() : TEXT("Unknown"));
	}

	if (const FByteProperty* ByteProp = CastField<FByteProperty>(Prop))
	{
		if (ByteProp->Enum)
		{
			return FString::Printf(TEXT("enum:%s"), *ByteProp->Enum->GetName());
		}
		return TEXT("integer");
	}

	if (const FArrayProperty* ArrayProp = CastField<FArrayProperty>(Prop))
	{
		FString InnerType = GetPropertyTypeName(ArrayProp->Inner);
		return FString::Printf(TEXT("array:%s"), *InnerType);
	}

	if (const FSetProperty* SetProp = CastField<FSetProperty>(Prop))
	{
		FString ElementType = GetPropertyTypeName(SetProp->ElementProp);
		return FString::Printf(TEXT("set:%s"), *ElementType);
	}

	if (const FMapProperty* MapProp = CastField<FMapProperty>(Prop))
	{
		FString KeyType = GetPropertyTypeName(MapProp->KeyProp);
		FString ValueType = GetPropertyTypeName(MapProp->ValueProp);
		return FString::Printf(TEXT("map:%s:%s"), *KeyType, *ValueType);
	}

	if (CastField<FSoftObjectProperty>(Prop) || CastField<FSoftClassProperty>(Prop))
	{
		return TEXT("softPath");
	}

	return TEXT("unknown");
}

// ---------------------------------------------------------------------------
// ExtractPropertyMeta
// ---------------------------------------------------------------------------

void UUWSchemaGenerator::ExtractPropertyMeta(FProperty* Prop, TSharedPtr<FJsonObject> Schema)
{
	if (!Prop || !Schema.IsValid())
	{
		return;
	}

	// Numeric constraints from metadata
#if WITH_EDITORONLY_DATA
	const FString* ClampMin = Prop->FindMetaData(TEXT("ClampMin"));
	if (ClampMin && !ClampMin->IsEmpty())
	{
		Schema->SetNumberField(TEXT("minimum"), FCString::Atod(**ClampMin));
	}

	const FString* ClampMax = Prop->FindMetaData(TEXT("ClampMax"));
	if (ClampMax && !ClampMax->IsEmpty())
	{
		Schema->SetNumberField(TEXT("maximum"), FCString::Atod(**ClampMax));
	}

	const FString* UIMin = Prop->FindMetaData(TEXT("UIMin"));
	if (UIMin && !UIMin->IsEmpty())
	{
		Schema->SetNumberField(TEXT("uiMinimum"), FCString::Atod(**UIMin));
	}

	const FString* UIMax = Prop->FindMetaData(TEXT("UIMax"));
	if (UIMax && !UIMax->IsEmpty())
	{
		Schema->SetNumberField(TEXT("uiMaximum"), FCString::Atod(**UIMax));
	}
#endif // WITH_EDITORONLY_DATA

	// Enum values
	if (const FEnumProperty* EnumProp = CastField<FEnumProperty>(Prop))
	{
		UEnum* Enum = EnumProp->GetEnum();
		if (Enum)
		{
			TArray<TSharedPtr<FJsonValue>> EnumValues;
			for (int32 i = 0; i < Enum->NumEnums() - 1; ++i) // -1 to skip _MAX
			{
#if WITH_EDITORONLY_DATA
				if (!Enum->HasMetaData(TEXT("Hidden"), i))
#endif
				{
					EnumValues.Add(MakeShareable(new FJsonValueString(Enum->GetNameStringByIndex(i))));
				}
			}
			Schema->SetArrayField(TEXT("enum"), EnumValues);
		}
	}
	else if (const FByteProperty* ByteProp = CastField<FByteProperty>(Prop))
	{
		if (ByteProp->Enum)
		{
			TArray<TSharedPtr<FJsonValue>> EnumValues;
			for (int32 i = 0; i < ByteProp->Enum->NumEnums() - 1; ++i)
			{
#if WITH_EDITORONLY_DATA
				if (!ByteProp->Enum->HasMetaData(TEXT("Hidden"), i))
#endif
				{
					EnumValues.Add(MakeShareable(new FJsonValueString(ByteProp->Enum->GetNameStringByIndex(i))));
				}
			}
			Schema->SetArrayField(TEXT("enum"), EnumValues);
		}
	}

	// Struct sub-fields
	if (const FStructProperty* StructProp = CastField<FStructProperty>(Prop))
	{
		UScriptStruct* Struct = StructProp->Struct;
		if (!Struct)
		{
			return;
		}

		FName StructName = Struct->GetFName();
		TSharedPtr<FJsonObject> SubFields = MakeShareable(new FJsonObject());

		if (StructName == NAME_Vector || StructName == TEXT("Vector3d"))
		{
			SubFields->SetStringField(TEXT("x"), TEXT("number"));
			SubFields->SetStringField(TEXT("y"), TEXT("number"));
			SubFields->SetStringField(TEXT("z"), TEXT("number"));
			Schema->SetObjectField(TEXT("fields"), SubFields);
		}
		else if (StructName == NAME_Rotator)
		{
			SubFields->SetStringField(TEXT("pitch"), TEXT("number"));
			SubFields->SetStringField(TEXT("yaw"), TEXT("number"));
			SubFields->SetStringField(TEXT("roll"), TEXT("number"));
			Schema->SetObjectField(TEXT("fields"), SubFields);
		}
		else if (StructName == NAME_Color)
		{
			SubFields->SetStringField(TEXT("r"), TEXT("integer"));
			SubFields->SetStringField(TEXT("g"), TEXT("integer"));
			SubFields->SetStringField(TEXT("b"), TEXT("integer"));
			SubFields->SetStringField(TEXT("a"), TEXT("integer"));
			Schema->SetObjectField(TEXT("fields"), SubFields);
		}
		else if (StructName == NAME_LinearColor)
		{
			SubFields->SetStringField(TEXT("r"), TEXT("number"));
			SubFields->SetStringField(TEXT("g"), TEXT("number"));
			SubFields->SetStringField(TEXT("b"), TEXT("number"));
			SubFields->SetStringField(TEXT("a"), TEXT("number"));
			Schema->SetObjectField(TEXT("fields"), SubFields);
		}
	}

	// Array inner type
	if (const FArrayProperty* ArrayProp = CastField<FArrayProperty>(Prop))
	{
		Schema->SetStringField(TEXT("items"), GetPropertyTypeName(ArrayProp->Inner));
	}

	// EditCondition metadata
#if WITH_EDITORONLY_DATA
	const FString* EditCondition = Prop->FindMetaData(TEXT("EditCondition"));
	if (EditCondition && !EditCondition->IsEmpty())
	{
		Schema->SetStringField(TEXT("editCondition"), *EditCondition);
	}

	// Units metadata
	const FString* Units = Prop->FindMetaData(TEXT("Units"));
	if (Units && !Units->IsEmpty())
	{
		Schema->SetStringField(TEXT("units"), *Units);
	}
#endif // WITH_EDITORONLY_DATA
}

// ---------------------------------------------------------------------------
// BuildPropertySchema
// ---------------------------------------------------------------------------

TSharedPtr<FJsonObject> UUWSchemaGenerator::BuildPropertySchema(FProperty* Prop)
{
	if (!Prop)
	{
		return nullptr;
	}

	TSharedPtr<FJsonObject> Schema = MakeShareable(new FJsonObject());

	Schema->SetStringField(TEXT("name"), Prop->GetName());
	Schema->SetStringField(TEXT("type"), GetPropertyTypeName(Prop));

	// Category metadata
#if WITH_EDITORONLY_DATA
	const FString* Category = Prop->FindMetaData(TEXT("Category"));
	if (Category && !Category->IsEmpty())
	{
		Schema->SetStringField(TEXT("category"), *Category);
	}

	// Description from ToolTip
	const FString* ToolTip = Prop->FindMetaData(TEXT("ToolTip"));
	if (ToolTip && !ToolTip->IsEmpty())
	{
		Schema->SetStringField(TEXT("description"), *ToolTip);
	}
#endif // WITH_EDITORONLY_DATA

	// Read-only flags
	if (Prop->HasAnyPropertyFlags(CPF_BlueprintReadOnly) && !Prop->HasAnyPropertyFlags(CPF_BlueprintVisible))
	{
		Schema->SetBoolField(TEXT("readOnly"), true);
	}

	// Replicated
	if (Prop->HasAnyPropertyFlags(CPF_Net))
	{
		Schema->SetBoolField(TEXT("replicated"), true);
	}

	// Extract constraints, enum values, struct sub-fields
	ExtractPropertyMeta(Prop, Schema);

	return Schema;
}

// ---------------------------------------------------------------------------
// BuildClassSchema
// ---------------------------------------------------------------------------

TSharedPtr<FJsonObject> UUWSchemaGenerator::BuildClassSchema(UClass* Class)
{
	if (!Class)
	{
		return nullptr;
	}

	TSharedPtr<FJsonObject> ClassObj = MakeShareable(new FJsonObject());

	// Class identity
	ClassObj->SetStringField(TEXT("className"), Class->GetName());

	// Display name — check metadata first, fall back to class name
#if WITH_EDITORONLY_DATA
	const FString& DisplayMeta = Class->GetMetaData(TEXT("DisplayName"));
	if (!DisplayMeta.IsEmpty())
	{
		ClassObj->SetStringField(TEXT("displayName"), DisplayMeta);
	}
	else
#endif // WITH_EDITORONLY_DATA
	{
		// Strip prefix (A for actors, U for objects) for a cleaner display name
		FString CleanName = Class->GetName();
		if (CleanName.StartsWith(TEXT("A")) || CleanName.StartsWith(TEXT("U")))
		{
			CleanName = CleanName.RightChop(1);
		}
		ClassObj->SetStringField(TEXT("displayName"), CleanName);
	}

	// Class path — fully qualified so it can be used for spawning
	ClassObj->SetStringField(TEXT("classPath"), Class->GetPathName());

	// Parent class
	UClass* SuperClass = Class->GetSuperClass();
	if (SuperClass)
	{
		ClassObj->SetStringField(TEXT("parentClass"), SuperClass->GetName());
	}

	// Category metadata
#if WITH_EDITORONLY_DATA
	const FString& CategoryMeta = Class->GetMetaData(TEXT("Category"));
	if (!CategoryMeta.IsEmpty())
	{
		ClassObj->SetStringField(TEXT("category"), CategoryMeta);
	}

	// ToolTip / description
	const FString& ToolTipMeta = Class->GetMetaData(TEXT("ToolTip"));
	if (!ToolTipMeta.IsEmpty())
	{
		ClassObj->SetStringField(TEXT("description"), ToolTipMeta);
	}
#endif // WITH_EDITORONLY_DATA

	// Properties — only those the editor can see (CPF_Edit), not transient, not deprecated
	TSharedPtr<FJsonObject> PropertiesObj = MakeShareable(new FJsonObject());
	int32 PropertyCount = 0;

	for (TFieldIterator<FProperty> PropIt(Class, EFieldIteratorFlags::ExcludeSuper); PropIt; ++PropIt)
	{
		FProperty* Prop = *PropIt;
		if (!Prop)
		{
			continue;
		}

		// Only include editable, non-transient, non-deprecated properties
		const bool bIsEditable = Prop->HasAnyPropertyFlags(CPF_Edit);
		const bool bIsTransient = Prop->HasAnyPropertyFlags(CPF_Transient);
		const bool bIsDeprecated = Prop->HasAnyPropertyFlags(CPF_Deprecated);

		if (!bIsEditable || bIsTransient || bIsDeprecated)
		{
			continue;
		}

		TSharedPtr<FJsonObject> PropSchema = BuildPropertySchema(Prop);
		if (PropSchema.IsValid())
		{
			PropertiesObj->SetObjectField(Prop->GetName(), PropSchema);
			++PropertyCount;
		}
	}

	ClassObj->SetObjectField(TEXT("properties"), PropertiesObj);
	ClassObj->SetNumberField(TEXT("propertyCount"), PropertyCount);

	return ClassObj;
}

// ---------------------------------------------------------------------------
// GenerateFullSchema
// ---------------------------------------------------------------------------

FString UUWSchemaGenerator::GenerateFullSchema()
{
	TSharedPtr<FJsonObject> Root = MakeShareable(new FJsonObject());
	Root->SetStringField(TEXT("$schema"), TEXT("http://json-schema.org/draft-07/schema#"));
	Root->SetStringField(TEXT("title"), TEXT("UEWorlds Class Schema"));

	// Gather all derived classes of AUWPrimitive
	TArray<UClass*> DerivedClasses;
	GetDerivedClasses(AUWPrimitive::StaticClass(), DerivedClasses, true);

	TSharedPtr<FJsonObject> ClassesObj = MakeShareable(new FJsonObject());

	for (UClass* DerivedClass : DerivedClasses)
	{
		if (!IsSpawnableUWClass(DerivedClass))
		{
			continue;
		}

		TSharedPtr<FJsonObject> ClassSchema = BuildClassSchema(DerivedClass);
		if (ClassSchema.IsValid())
		{
			ClassesObj->SetObjectField(DerivedClass->GetName(), ClassSchema);
		}
	}

	Root->SetObjectField(TEXT("classes"), ClassesObj);

	// Also include the base class schema for reference (even though it's abstract)
	TSharedPtr<FJsonObject> BaseSchema = BuildClassSchema(AUWPrimitive::StaticClass());
	if (BaseSchema.IsValid())
	{
		Root->SetObjectField(TEXT("baseClass"), BaseSchema);
	}

	return JsonObjToString(Root);
}

// ---------------------------------------------------------------------------
// GenerateClassSchema
// ---------------------------------------------------------------------------

FString UUWSchemaGenerator::GenerateClassSchema(UClass* Class)
{
	if (!Class)
	{
		TSharedPtr<FJsonObject> ErrorObj = MakeShareable(new FJsonObject());
		ErrorObj->SetStringField(TEXT("error"), TEXT("Null class provided"));
		return JsonObjToString(ErrorObj);
	}

	TSharedPtr<FJsonObject> ClassSchema = BuildClassSchema(Class);
	if (!ClassSchema.IsValid())
	{
		TSharedPtr<FJsonObject> ErrorObj = MakeShareable(new FJsonObject());
		ErrorObj->SetStringField(TEXT("error"), FString::Printf(TEXT("Failed to build schema for %s"), *Class->GetName()));
		return JsonObjToString(ErrorObj);
	}

	return JsonObjToString(ClassSchema);
}

// ---------------------------------------------------------------------------
// GenerateClassCatalog
// ---------------------------------------------------------------------------

FString UUWSchemaGenerator::GenerateClassCatalog()
{
	TArray<TSharedPtr<FJsonValue>> CatalogArray;

	TArray<UClass*> DerivedClasses;
	GetDerivedClasses(AUWPrimitive::StaticClass(), DerivedClasses, true);

	for (UClass* DerivedClass : DerivedClasses)
	{
		if (!IsSpawnableUWClass(DerivedClass))
		{
			continue;
		}

		TSharedPtr<FJsonObject> Entry = MakeShareable(new FJsonObject());
		Entry->SetStringField(TEXT("className"), DerivedClass->GetName());
		Entry->SetStringField(TEXT("classPath"), DerivedClass->GetPathName());

		// Count editable properties
		int32 PropCount = 0;
		for (TFieldIterator<FProperty> PropIt(DerivedClass, EFieldIteratorFlags::ExcludeSuper); PropIt; ++PropIt)
		{
			FProperty* Prop = *PropIt;
			if (Prop && Prop->HasAnyPropertyFlags(CPF_Edit) &&
				!Prop->HasAnyPropertyFlags(CPF_Transient) &&
				!Prop->HasAnyPropertyFlags(CPF_Deprecated))
			{
				++PropCount;
			}
		}
		Entry->SetNumberField(TEXT("propertyCount"), PropCount);

		// Description if available
#if WITH_EDITORONLY_DATA
		const FString& ToolTipMeta = DerivedClass->GetMetaData(TEXT("ToolTip"));
		if (!ToolTipMeta.IsEmpty())
		{
			Entry->SetStringField(TEXT("description"), ToolTipMeta);
		}
#endif // WITH_EDITORONLY_DATA

		CatalogArray.Add(MakeShareable(new FJsonValueObject(Entry)));
	}

	return JsonArrayToString(CatalogArray);
}

// ---------------------------------------------------------------------------
// GenerateTagSchema
// ---------------------------------------------------------------------------

FString UUWSchemaGenerator::GenerateTagSchema()
{
	TArray<TSharedPtr<FJsonValue>> TagArray;

	UGameplayTagsManager& TagManager = UGameplayTagsManager::Get();

	FGameplayTagContainer AllTags;
	TagManager.RequestAllGameplayTags(AllTags, true);

	for (const FGameplayTag& Tag : AllTags)
	{
		FString TagName = Tag.ToString();

		// Only include tags in UW or Taxonomy namespaces
		if (TagName.StartsWith(TEXT("UW.")) || TagName.StartsWith(TEXT("Taxonomy.")))
		{
			TagArray.Add(MakeShareable(new FJsonValueString(TagName)));
		}
	}

	// Sort alphabetically for deterministic output
	TagArray.Sort([](const TSharedPtr<FJsonValue>& A, const TSharedPtr<FJsonValue>& B)
	{
		return A->AsString() < B->AsString();
	});

	return JsonArrayToString(TagArray);
}
