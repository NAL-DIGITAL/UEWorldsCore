// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creator/UWWorldFormat.h"

/**
 * One document placed inside another, the way a scene is placed inside a scene.
 *
 * A record carrying a `DocumentRef` is not an actor — it is a whole document standing at that
 * record's transform. Composing replaces it with the contents of that document: every ID inside is
 * prefixed with the record's own ID and a slash, every root's transform is composed with the
 * record's, every connection and parent link is remapped to match, and the record's `Overrides` are
 * applied on top.
 *
 * The prefix is the point. `hall/door_left` says where the thing came from, survives a `grep`, and
 * means the same thing tomorrow — which an index or a GUID would not.
 *
 * This is a level above `FUWTemplateResolver`: a template is one actor inheriting from another,
 * a DocumentRef is a scene inside a scene. They compose in that order — nesting first, then
 * templates inside the result.
 */
struct UWCREATOR_API FUWDocumentComposer
{
	/** Finds the document a `DocumentRef` names. False when there is no such document. */
	using FLoader = TFunction<bool(const FString& /*Ref*/, FUWWorldDocument& /*OutDocument*/)>;

	/** What separates an instance's ID from an ID inside it. */
	static const TCHAR* IDSeparator;

	/**
	 * How deep one document may place another.
	 *
	 * The same number the template resolver uses. A cycle is caught on its own and reported; this
	 * only catches a chain that is legitimately absurd.
	 */
	static constexpr int32 MaxDepth = 16;

	/**
	 * Expands every `DocumentRef` in the document, in place.
	 *
	 * Returns false when something could not be expanded — a missing document, a cycle, a chain too
	 * deep. Everything that *could* be expanded still is, and the reason for each failure is added
	 * to `OutProblems`: a level with one broken reference should open with one thing missing, not
	 * refuse to open.
	 */
	static bool Compose(FUWWorldDocument& Document, const FLoader& Loader, TArray<FString>& OutProblems);

	/** A loader that reads `*.uworld.json` out of a folder; empty folder means the default one. */
	static FLoader FolderLoader(const FString& Folder = FString());

	/** A loader for documents already in hand, keyed by the name a `DocumentRef` would use. */
	static FLoader MapLoader(const TMap<FString, FUWWorldDocument>& Documents);

	/** Every document this one places inside itself, directly. Does not follow them further. */
	static TArray<FString> DirectReferences(const FUWWorldDocument& Document);
};
