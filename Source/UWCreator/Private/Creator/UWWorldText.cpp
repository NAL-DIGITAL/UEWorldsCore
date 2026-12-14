// Copyright NALWorlds Team. All Rights Reserved.

#include "Creator/UWWorldText.h"

#include "HAL/FileManager.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWWorldText, Log, All);

namespace
{
	/** Rebuilds a value with its object keys in order, dropping the ones that say nothing. */
	TSharedPtr<FJsonValue> Canonicalise(const TSharedPtr<FJsonValue>& Value);

	/**
	 * True for a value that carries no information: an empty string, an empty list, an object with
	 * nothing left in it. Each of these parses back to exactly what the struct already defaults to,
	 * so dropping it costs nothing and buys a file a person can read.
	 *
	 * Numbers and booleans are never dropped. Zero and false are values.
	 */
	bool SaysNothing(const TSharedPtr<FJsonValue>& Value)
	{
		if (!Value.IsValid() || Value->Type == EJson::Null)
		{
			return true;
		}
		if (Value->Type == EJson::String)
		{
			return Value->AsString().IsEmpty();
		}
		if (Value->Type == EJson::Array)
		{
			return Value->AsArray().Num() == 0;
		}
		if (Value->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> Object = Value->AsObject();
			return !Object.IsValid() || Object->Values.Num() == 0;
		}
		return false;
	}

	TSharedPtr<FJsonObject> CanonicaliseObject(const TSharedPtr<FJsonObject>& In)
	{
		TSharedPtr<FJsonObject> Out = MakeShared<FJsonObject>();
		if (!In.IsValid())
		{
			return Out;
		}

		// The key type of FJsonObject::Values is UE::FSharedString in 5.8, not FString, so the keys
		// are copied out as strings we can sort and hand back through the FStringView interface.
		TArray<FString> Keys;
		Keys.Reserve(In->Values.Num());
		for (const auto& Pair : In->Values)
		{
			Keys.Add(FString(Pair.Key.ToView()));
		}
		Keys.Sort();

		for (const FString& Key : Keys)
		{
			const TSharedPtr<FJsonValue> Cleaned = Canonicalise(In->TryGetField(Key));
			if (!SaysNothing(Cleaned))
			{
				Out->SetField(Key, Cleaned);
			}
		}
		return Out;
	}

	TSharedPtr<FJsonValue> Canonicalise(const TSharedPtr<FJsonValue>& Value)
	{
		if (!Value.IsValid())
		{
			return nullptr;
		}

		if (Value->Type == EJson::Object)
		{
			return MakeShared<FJsonValueObject>(CanonicaliseObject(Value->AsObject()));
		}

		if (Value->Type == EJson::Array)
		{
			// Elements are never dropped, however empty they look: an index is a position, and
			// removing one silently renumbers everything after it.
			TArray<TSharedPtr<FJsonValue>> Out;
			for (const TSharedPtr<FJsonValue>& Element : Value->AsArray())
			{
				Out.Add(Canonicalise(Element));
			}
			return MakeShared<FJsonValueArray>(Out);
		}

		return Value;
	}
}

const TCHAR* UWWorldText::Extension = TEXT(".uworld.json");

FString UWWorldText::DefaultFolder()
{
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Worlds"));
}

FString UWWorldText::PathFor(const FString& DocumentName, const FString& Folder)
{
	const FString Where = Folder.IsEmpty() ? DefaultFolder() : Folder;
	const FString Leaf = DocumentName.EndsWith(Extension) ? DocumentName : DocumentName + Extension;
	return Where / Leaf;
}

FString UWWorldText::NameFor(const FString& Path)
{
	FString Leaf = FPaths::GetCleanFilename(Path);
	if (Leaf.EndsWith(Extension))
	{
		Leaf.LeftChopInline(FCString::Strlen(Extension));
	}
	return Leaf;
}

FString UWWorldText::ShortClassName(const FString& ClassPath)
{
	// "/Script/UWObjects.UWSwitch" → "UWSwitch"; "/Game/BP/BP_Door.BP_Door_C" → "BP_Door_C".
	FString Name = ClassPath;
	int32 Dot = INDEX_NONE;
	if (Name.FindLastChar(TEXT('.'), Dot))
	{
		Name.RightChopInline(Dot + 1);
	}
	int32 Slash = INDEX_NONE;
	if (Name.FindLastChar(TEXT('/'), Slash))
	{
		Name.RightChopInline(Slash + 1);
	}
	return Name.IsEmpty() ? TEXT("Actor") : Name;
}

FString UWWorldText::ToText(const FUWWorldDocument& Document)
{
	TSharedPtr<FJsonObject> Raw = FJsonObjectConverter::UStructToJsonObject(Document, 0, 0);
	if (!Raw.IsValid())
	{
		UE_LOG(LogUWWorldText, Error, TEXT("Could not turn the document into JSON"));
		return FString();
	}

	FString Text;
	const TSharedRef<TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>> Writer =
		TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&Text);
	FJsonSerializer::Serialize(CanonicaliseObject(Raw).ToSharedRef(), Writer);

	// UE's pretty writer uses the platform line terminator, so the same document would differ
	// between a Windows machine and everyone else's.
	Text.ReplaceInline(TEXT("\r\n"), TEXT("\n"));
	if (!Text.EndsWith(TEXT("\n")))
	{
		Text.Append(TEXT("\n"));
	}
	return Text;
}

bool UWWorldText::FromText(const FString& Text, FUWWorldDocument& OutDocument)
{
	if (Text.IsEmpty())
	{
		return false;
	}

	// Not UUWWorldSerializer::JsonToDocument: that resolves templates, and a file that expanded its
	// own templates on load would come back expanded on the next save.
	return FJsonObjectConverter::JsonObjectStringToUStruct(Text, &OutDocument, 0, 0);
}

bool UWWorldText::SaveToFile(const FUWWorldDocument& Document, const FString& Path)
{
	const FString Text = ToText(Document);
	if (Text.IsEmpty())
	{
		return false;
	}

	// UTF-8 without a BOM: a BOM is invisible in an editor and breaks every tool that reads the
	// first byte, which is the same trap the uproject sits in.
	FTCHARToUTF8 Utf8(*Text);
	TArray<uint8> Bytes;
	Bytes.Append(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());

	if (!FFileHelper::SaveArrayToFile(Bytes, *Path))
	{
		UE_LOG(LogUWWorldText, Error, TEXT("Could not write '%s'"), *Path);
		return false;
	}
	return true;
}

bool UWWorldText::LoadFromFile(const FString& Path, FUWWorldDocument& OutDocument)
{
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		UE_LOG(LogUWWorldText, Warning, TEXT("No document at '%s'"), *Path);
		return false;
	}
	if (!FromText(Text, OutDocument))
	{
		UE_LOG(LogUWWorldText, Error, TEXT("'%s' is not a world document"), *Path);
		return false;
	}
	return true;
}

TArray<FString> UWWorldText::FindDocuments(const FString& Folder)
{
	const FString Where = Folder.IsEmpty() ? DefaultFolder() : Folder;

	TArray<FString> Found;
	IFileManager::Get().FindFilesRecursive(Found, *Where, TEXT("*.uworld.json"),
		/*Files=*/true, /*Directories=*/false);

	// Sorted, because the order a file system hands files back in is nobody's contract.
	Found.Sort();
	return Found;
}

bool UWWorldText::EnsureStableIDs(FUWWorldDocument& Document, TArray<FString>& OutProblems)
{
	TSet<FString> Taken;
	for (const FUWActorRecord& Record : Document.Actors)
	{
		if (!Record.ActorID.IsEmpty())
		{
			if (Taken.Contains(Record.ActorID))
			{
				OutProblems.Add(FString::Printf(
					TEXT("Two actors are both called '%s'; a reference to it means nothing"),
					*Record.ActorID));
			}
			Taken.Add(Record.ActorID);
		}
	}

	bool bChanged = false;
	for (FUWActorRecord& Record : Document.Actors)
	{
		if (!Record.ActorID.IsEmpty())
		{
			continue;
		}

		const FString Stem = Record.DocumentRef.IsEmpty()
			? ShortClassName(Record.ClassPath)
			: NameFor(Record.DocumentRef);

		// The first free number for that stem, so the same document always names things the same
		// way however many times it is saved.
		for (int32 Number = 1; ; ++Number)
		{
			const FString Candidate = FString::Printf(TEXT("%s_%03d"), *Stem, Number);
			if (!Taken.Contains(Candidate))
			{
				Record.ActorID = Candidate;
				Taken.Add(Candidate);
				bChanged = true;
				break;
			}
		}
	}
	return bChanged;
}
