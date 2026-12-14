// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWLuaExtensionRegistry.h"

#include "Core/IUWLuaExtension.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWLuaExtensions, Log, All);

namespace
{
	TArray<IUWLuaExtension*>& Extensions()
	{
		// Function-local: the registry is written to from module startup code, and a file
		// scope TArray would be racing the dynamic initialiser of whichever module got
		// there first.
		static TArray<IUWLuaExtension*> Registered;
		return Registered;
	}
}

bool FUWLuaExtensionRegistry::IsValidTableName(const FString& Name)
{
	if (Name.IsEmpty())
	{
		return false;
	}

	const TCHAR First = Name[0];
	if (!FChar::IsAlpha(First) && First != TEXT('_'))
	{
		return false;
	}

	for (int32 Index = 1; Index < Name.Len(); ++Index)
	{
		const TCHAR Character = Name[Index];
		if (!FChar::IsAlnum(Character) && Character != TEXT('_'))
		{
			return false;
		}
	}
	return true;
}

bool FUWLuaExtensionRegistry::Register(IUWLuaExtension* Extension)
{
	if (Extension == nullptr)
	{
		UE_LOG(LogUWLuaExtensions, Warning, TEXT("A null Lua extension was not registered."));
		return false;
	}

	const FString TableName = Extension->GetTableName();
	if (!IsValidTableName(TableName))
	{
		UE_LOG(LogUWLuaExtensions, Warning,
			TEXT("Lua extension table name '%s' is not a plain identifier; not registered."),
			*TableName);
		return false;
	}

	TArray<IUWLuaExtension*>& Registered = Extensions();

	if (Registered.Contains(Extension))
	{
		UE_LOG(LogUWLuaExtensions, Warning,
			TEXT("Lua extension 'uw.%s' is already registered."), *TableName);
		return false;
	}

	const bool bNameTaken = Registered.ContainsByPredicate(
		[&TableName](const IUWLuaExtension* Existing)
		{
			return Existing->GetTableName() == TableName;
		});

	if (bNameTaken)
	{
		UE_LOG(LogUWLuaExtensions, Warning,
			TEXT("Lua table name 'uw.%s' is already claimed by another extension; not registered. "
			     "Two owners of one name is a bug, and the second one winning silently is worse."),
			*TableName);
		return false;
	}

	Registered.Add(Extension);
	UE_LOG(LogUWLuaExtensions, Log, TEXT("Lua extension 'uw.%s' registered (%d functions)."),
		*TableName, Extension->GetFunctionNames().Num());
	return true;
}

void FUWLuaExtensionRegistry::Unregister(IUWLuaExtension* Extension)
{
	if (Extension == nullptr)
	{
		return;
	}

	if (Extensions().Remove(Extension) > 0)
	{
		UE_LOG(LogUWLuaExtensions, Log, TEXT("Lua extension 'uw.%s' unregistered."),
			*Extension->GetTableName());
	}
}

bool FUWLuaExtensionRegistry::Contains(const IUWLuaExtension* Extension)
{
	return Extension != nullptr && Extensions().Contains(Extension);
}

TArray<IUWLuaExtension*> FUWLuaExtensionRegistry::Get()
{
	return Extensions();
}
