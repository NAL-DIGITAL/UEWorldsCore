// Copyright NALWorlds Team. All Rights Reserved.

#include "UWCreatorToolset.h"

#include "Creator/UWWorldFormat.h"
#include "Creator/UWWorldSerializer.h"
#include "Primitives/UWPrimitive.h"

#include "Editor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameplayTagsManager.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(UWCreatorToolset)

namespace
{
	FString ResolveWorldPath(const FString& InPath)
	{
		if (InPath.IsEmpty())
		{
			return FString();
		}
		if (FPaths::FileExists(InPath))
		{
			return InPath;
		}
		const FString ContentCandidate = FPaths::Combine(FPaths::ProjectContentDir(), InPath);
		if (FPaths::FileExists(ContentCandidate))
		{
			return ContentCandidate;
		}
		const FString WorldsCandidate = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Worlds"), InPath);
		if (FPaths::FileExists(WorldsCandidate))
		{
			return WorldsCandidate;
		}
		return InPath;
	}
}

TArray<FUWWorldDocumentSummary> UUWCreatorToolset::ListWorldDocuments()
{
	TArray<FUWWorldDocumentSummary> Results;
	const FString WorldsDir = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Worlds"));
	if (!FPaths::DirectoryExists(WorldsDir))
	{
		return Results;
	}

	TArray<FString> Files;
	IFileManager::Get().FindFilesRecursive(Files, *WorldsDir, TEXT("*.uworld.json"), true, false);
	Files.Sort();

	for (const FString& File : Files)
	{
		FUWWorldDocumentSummary Summary;
		Summary.FilePath = File;

		FString JsonText;
		FUWWorldDocument Doc;
		if (FFileHelper::LoadFileToString(JsonText, *File) && UUWWorldSerializer::JsonToDocument(JsonText, Doc))
		{
			Summary.WorldName = Doc.Metadata.WorldName.IsEmpty() ? FPaths::GetBaseFilename(File) : Doc.Metadata.WorldName;
			Summary.SchemaVersion = Doc.Metadata.SchemaVersion;
			Summary.ActorCount = Doc.Actors.Num();
			Summary.ConnectionCount = Doc.Connections.Num();
			Summary.StyleTheme = Doc.Metadata.StyleBible.Theme;
		}
		else
		{
			Summary.WorldName = FPaths::GetBaseFilename(File);
		}

		Results.Add(MoveTemp(Summary));
	}

	return Results;
}

FUWWorldValidationReport UUWCreatorToolset::ValidateWorldDocument(const FString& FilePath)
{
	FUWWorldValidationReport Report;
	const FString ResolvedPath = ResolveWorldPath(FilePath);

	if (ResolvedPath.IsEmpty() || !FPaths::FileExists(ResolvedPath))
	{
		Report.Errors.Add(FString::Printf(TEXT("World document not found: '%s'"), *FilePath));
		return Report;
	}

	FString JsonText;
	if (!FFileHelper::LoadFileToString(JsonText, *ResolvedPath))
	{
		Report.Errors.Add(FString::Printf(TEXT("Failed to read file: '%s'"), *ResolvedPath));
		return Report;
	}

	FUWWorldDocument Doc;
	if (!UUWWorldSerializer::JsonToDocument(JsonText, Doc))
	{
		Report.Errors.Add(FString::Printf(TEXT("Failed to parse FUWWorldDocument JSON: '%s'"), *ResolvedPath));
		return Report;
	}

	Report.SchemaVersion = Doc.Metadata.SchemaVersion;
	Report.ActorCount = Doc.Actors.Num();
	Report.ConnectionCount = Doc.Connections.Num();

	TSet<FString> SeenActorIDs;
	for (int32 Idx = 0; Idx < Doc.Actors.Num(); ++Idx)
	{
		const FUWActorRecord& Actor = Doc.Actors[Idx];
		if (Actor.ActorID.IsEmpty())
		{
			Report.Errors.Add(FString::Printf(TEXT("Actor[%d] has empty ActorID"), Idx));
		}
		else if (SeenActorIDs.Contains(Actor.ActorID))
		{
			Report.Errors.Add(FString::Printf(TEXT("Duplicate ActorID '%s'"), *Actor.ActorID));
		}
		else
		{
			SeenActorIDs.Add(Actor.ActorID);
		}

		if (Actor.DocumentRef.IsEmpty() && !Actor.bIsTemplate)
		{
			if (Actor.ClassPath.IsEmpty())
			{
				Report.Errors.Add(FString::Printf(TEXT("Actor '%s' has empty ClassPath"), *Actor.ActorID));
			}
			else
			{
				const FString ResolvedClass = UUWWorldSerializer::ResolveClassPath(Actor.ClassPath);
				if (Actor.ClassPath.StartsWith(TEXT("uw:"), ESearchCase::IgnoreCase) && ResolvedClass == Actor.ClassPath)
				{
					Report.Errors.Add(FString::Printf(TEXT("Actor '%s' uses unknown logical alias '%s'"), *Actor.ActorID, *Actor.ClassPath));
				}
				else if (!ResolvedClass.StartsWith(TEXT("/Script/")) && !ResolvedClass.StartsWith(TEXT("/Game/")))
				{
					Report.Warnings.Add(FString::Printf(TEXT("Actor '%s' has non-standard ClassPath '%s'"), *Actor.ActorID, *ResolvedClass));
				}
			}
		}
	}

	for (int32 Idx = 0; Idx < Doc.Connections.Num(); ++Idx)
	{
		const FUWConnectionRecord& Conn = Doc.Connections[Idx];
		if (!SeenActorIDs.Contains(Conn.SourceActorID))
		{
			Report.Errors.Add(FString::Printf(TEXT("Connection[%d] references missing SourceActorID '%s'"), Idx, *Conn.SourceActorID));
		}
		if (!SeenActorIDs.Contains(Conn.TargetActorID))
		{
			Report.Errors.Add(FString::Printf(TEXT("Connection[%d] references missing TargetActorID '%s'"), Idx, *Conn.TargetActorID));
		}
	}

	Report.bValid = (Report.Errors.Num() == 0);
	return Report;
}

FUWPrimitiveAliasEntry UUWCreatorToolset::ResolvePrimitiveAlias(const FString& AliasOrClassPath)
{
	FUWPrimitiveAliasEntry Entry;
	Entry.CanonicalClassPath = UUWWorldSerializer::ResolveClassPath(AliasOrClassPath);
	Entry.LogicalAlias = UUWWorldSerializer::GetLogicalAliasForClassPath(Entry.CanonicalClassPath);
	return Entry;
}

TArray<FUWPrimitiveAliasEntry> UUWCreatorToolset::ListPrimitiveAliases()
{
	const TMap<FString, FString> Aliases = UUWWorldSerializer::GetAllLogicalAliases();
	TArray<FString> Keys;
	Aliases.GetKeys(Keys);
	Keys.Sort();

	TArray<FUWPrimitiveAliasEntry> Results;
	Results.Reserve(Keys.Num());
	for (const FString& Key : Keys)
	{
		FUWPrimitiveAliasEntry Entry;
		Entry.LogicalAlias = Key;
		Entry.CanonicalClassPath = Aliases[Key];
		Results.Add(MoveTemp(Entry));
	}
	return Results;
}

TArray<FString> UUWCreatorToolset::QueryTaxonomyTags(const FString& AxisPrefix)
{
	const FString EffectivePrefix = AxisPrefix.IsEmpty() ? TEXT("UW") : AxisPrefix;
	UGameplayTagsManager& TagManager = UGameplayTagsManager::Get();

	FGameplayTagContainer AllTags;
	TagManager.RequestAllGameplayTags(AllTags, false);

	TArray<FString> Matching;
	for (const FGameplayTag& Tag : AllTags)
	{
		const FString Name = Tag.GetTagName().ToString();
		if (Name.Equals(EffectivePrefix, ESearchCase::IgnoreCase)
			|| Name.StartsWith(EffectivePrefix + TEXT("."), ESearchCase::IgnoreCase))
		{
			Matching.Add(Name);
		}
	}
	Matching.Sort();
	return Matching;
}

TArray<FUWPrimitiveSignalNode> UUWCreatorToolset::InspectEditorWorldSignals()
{
	TArray<FUWPrimitiveSignalNode> Nodes;
	UWorld* EditorWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!EditorWorld)
	{
		return Nodes;
	}

	for (TActorIterator<AUWPrimitive> It(EditorWorld); It; ++It)
	{
		AUWPrimitive* Prim = *It;
		if (!IsValid(Prim))
		{
			continue;
		}

		FUWPrimitiveSignalNode Node;
		Node.ActorName = Prim->GetName();
		Node.PrimitiveID = Prim->GetPrimitiveID().ToString();
		Node.ClassPath = Prim->GetClass()->GetPathName();
		Node.LogicalAlias = UUWWorldSerializer::GetLogicalAliasForClassPath(Node.ClassPath);
		Node.Location = Prim->GetActorLocation();

		for (const TObjectPtr<AUWPrimitive>& Target : Prim->GetConnectedPrimitives())
		{
			if (IsValid(Target))
			{
				Node.ConnectedTargets.Add(Target->GetPrimitiveID().IsNone() ? Target->GetName() : Target->GetPrimitiveID().ToString());
			}
		}

		Nodes.Add(MoveTemp(Node));
	}

	return Nodes;
}

FString UUWCreatorToolset::ExportEditorWorldToJson(const FString& WorldName)
{
	UWorld* EditorWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!EditorWorld)
	{
		return FString();
	}

	FUWWorldDocument Doc = UUWWorldSerializer::WorldToDocument(EditorWorld);
	if (!WorldName.IsEmpty())
	{
		Doc.Metadata.WorldName = WorldName;
	}
	return UUWWorldSerializer::DocumentToJson(Doc);
}
