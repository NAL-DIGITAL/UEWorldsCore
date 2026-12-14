// Copyright NALWorlds Team. All Rights Reserved.

#include "Creator/UWDocumentComposer.h"

#include "Creator/UWWorldText.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWCompose, Log, All);

const TCHAR* FUWDocumentComposer::IDSeparator = TEXT("/");

namespace
{
	/** The three override names that mean the actor's own transform rather than a property on it. */
	const FString LocationKey = TEXT("Location");
	const FString RotationKey = TEXT("Rotation");
	const FString ScaleKey = TEXT("Scale");

	FString Prefixed(const FString& InstanceID, const FString& InnerID)
	{
		return InnerID.IsEmpty()
			? FString()
			: InstanceID + FUWDocumentComposer::IDSeparator + InnerID;
	}

	FTransform TransformOf(const FUWActorRecord& Record)
	{
		return FTransform(Record.Rotation.Quaternion(), Record.Location, Record.Scale);
	}

	void WriteTransform(FUWActorRecord& Record, const FTransform& Transform)
	{
		Record.Location = Transform.GetLocation();
		Record.Rotation = Transform.GetRotation().Rotator();
		Record.Scale = Transform.GetScale3D();
	}

	/**
	 * Applies one instance's overrides to the actors that came out of it.
	 *
	 * Keys read `InnerActorID.PropertyName`, split at the **last** dot: a property name never
	 * contains one, and an actor ID from a nested document might.
	 */
	void ApplyOverrides(const FUWActorRecord& Instance, TArray<FUWActorRecord>& Actors,
		int32 FirstExpanded, TArray<FString>& OutProblems)
	{
		// Sorted, so a document with two overrides applies them in the same order every time and a
		// mistake is reported in the same place every time.
		TArray<FString> Keys;
		Instance.Overrides.GetKeys(Keys);
		Keys.Sort();

		for (const FString& Key : Keys)
		{
			int32 Dot = INDEX_NONE;
			if (!Key.FindLastChar(TEXT('.'), Dot))
			{
				OutProblems.Add(FString::Printf(
					TEXT("'%s' overrides '%s', which does not say which actor: expected "
						 "'ActorID.PropertyName'"), *Instance.ActorID, *Key));
				continue;
			}

			const FString Target = Prefixed(Instance.ActorID, Key.Left(Dot));
			const FString PropertyName = Key.RightChop(Dot + 1);
			const FUWPropertyValue& Value = Instance.Overrides[Key];

			FUWActorRecord* Found = nullptr;
			for (int32 Index = FirstExpanded; Index < Actors.Num(); ++Index)
			{
				if (Actors[Index].ActorID == Target)
				{
					Found = &Actors[Index];
					break;
				}
			}

			if (!Found)
			{
				// Reported rather than ignored: an override that silently does nothing is how a
				// document drifts away from what its author believes it says.
				OutProblems.Add(FString::Printf(
					TEXT("'%s' overrides '%s', but there is no '%s' inside it"),
					*Instance.ActorID, *Key, *Target));
				continue;
			}

			if (PropertyName == LocationKey)
			{
				Found->Location = Value.GetVector();
			}
			else if (PropertyName == RotationKey)
			{
				Found->Rotation = Value.GetRotator();
			}
			else if (PropertyName == ScaleKey)
			{
				Found->Scale = Value.GetVector();
			}
			else
			{
				Found->Properties.Add(PropertyName, Value);
			}
		}
	}

	bool ComposeInternal(FUWWorldDocument& Document, const FUWDocumentComposer::FLoader& Loader,
		TArray<FString>& Stack, TArray<FString>& OutProblems)
	{
		bool bAllWell = true;

		TArray<FUWActorRecord> Composed;
		Composed.Reserve(Document.Actors.Num());

		TArray<FUWConnectionRecord> Inherited;

		for (const FUWActorRecord& Record : Document.Actors)
		{
			if (Record.DocumentRef.IsEmpty())
			{
				Composed.Add(Record);
				continue;
			}

			if (Record.ActorID.IsEmpty())
			{
				OutProblems.Add(FString::Printf(
					TEXT("A record placing '%s' has no ID, so nothing inside it could be named"),
					*Record.DocumentRef));
				bAllWell = false;
				continue;
			}

			if (Stack.Contains(Record.DocumentRef))
			{
				// The stack is the chain of documents currently being opened, so this is exactly
				// the definition of a cycle: a document that contains itself.
				OutProblems.Add(FString::Printf(
					TEXT("'%s' places '%s', which is already open above it — that is a loop"),
					*Record.ActorID, *Record.DocumentRef));
				bAllWell = false;
				continue;
			}

			if (Stack.Num() >= FUWDocumentComposer::MaxDepth)
			{
				OutProblems.Add(FString::Printf(
					TEXT("'%s' is more than %d documents deep; stopped there"),
					*Record.DocumentRef, FUWDocumentComposer::MaxDepth));
				bAllWell = false;
				continue;
			}

			FUWWorldDocument Inner;
			if (!Loader(Record.DocumentRef, Inner))
			{
				OutProblems.Add(FString::Printf(TEXT("'%s' places '%s', which was not found"),
					*Record.ActorID, *Record.DocumentRef));
				bAllWell = false;
				continue;
			}

			Stack.Push(Record.DocumentRef);
			bAllWell &= ComposeInternal(Inner, Loader, Stack, OutProblems);
			Stack.Pop();

			const FTransform Instance = TransformOf(Record);
			const int32 FirstExpanded = Composed.Num();

			for (FUWActorRecord Actor : Inner.Actors)
			{
				const bool bIsRoot = Actor.ParentActorID.IsEmpty();

				Actor.ActorID = Prefixed(Record.ActorID, Actor.ActorID);
				Actor.ParentActorID = Prefixed(Record.ActorID, Actor.ParentActorID);
				Actor.TemplateID = Prefixed(Record.ActorID, Actor.TemplateID);

				// A root is placed where the instance stands; anything attached to a parent is
				// already relative to that parent and must not be moved twice.
				if (bIsRoot)
				{
					WriteTransform(Actor, TransformOf(Actor) * Instance);
				}

				// Folders follow the nesting, so the editor's outliner reads like the file does.
				Actor.FolderPath = Actor.FolderPath.IsEmpty()
					? Record.ActorID
					: Record.ActorID / Actor.FolderPath;

				Composed.Add(MoveTemp(Actor));
			}

			for (FUWConnectionRecord Connection : Inner.Connections)
			{
				Connection.SourceActorID = Prefixed(Record.ActorID, Connection.SourceActorID);
				Connection.TargetActorID = Prefixed(Record.ActorID, Connection.TargetActorID);
				Inherited.Add(MoveTemp(Connection));
			}

			ApplyOverrides(Record, Composed, FirstExpanded, OutProblems);
		}

		Document.Actors = MoveTemp(Composed);
		Document.Connections.Append(MoveTemp(Inherited));
		return bAllWell;
	}
}

bool FUWDocumentComposer::Compose(FUWWorldDocument& Document, const FLoader& Loader,
	TArray<FString>& OutProblems)
{
	if (!Loader)
	{
		OutProblems.Add(TEXT("No loader, so no document could be opened"));
		return DirectReferences(Document).Num() == 0;
	}

	TArray<FString> Stack;
	const bool bAllWell = ComposeInternal(Document, Loader, Stack, OutProblems);

	for (const FString& Problem : OutProblems)
	{
		UE_LOG(LogUWCompose, Warning, TEXT("%s"), *Problem);
	}
	return bAllWell;
}

FUWDocumentComposer::FLoader FUWDocumentComposer::FolderLoader(const FString& Folder)
{
	return [Folder](const FString& Ref, FUWWorldDocument& Out)
	{
		return UWWorldText::LoadFromFile(UWWorldText::PathFor(Ref, Folder), Out);
	};
}

FUWDocumentComposer::FLoader FUWDocumentComposer::MapLoader(const TMap<FString, FUWWorldDocument>& Documents)
{
	// By value: a composer outlives the call that made it, and a map that has gone out of scope
	// underneath it is the kind of bug that only shows up in a packaged build.
	return [Documents](const FString& Ref, FUWWorldDocument& Out)
	{
		if (const FUWWorldDocument* Found = Documents.Find(Ref))
		{
			Out = *Found;
			return true;
		}
		return false;
	};
}

TArray<FString> FUWDocumentComposer::DirectReferences(const FUWWorldDocument& Document)
{
	TArray<FString> Refs;
	for (const FUWActorRecord& Record : Document.Actors)
	{
		if (!Record.DocumentRef.IsEmpty())
		{
			Refs.AddUnique(Record.DocumentRef);
		}
	}
	Refs.Sort();
	return Refs;
}
