// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creator/UWWorldFormat.h"

/**
 * A world as text on disk: `Content/Worlds/<name>.uworld.json`.
 *
 * The binary path in `UUWWorldSerializer` (UWLD v2, compressed) is for shipping a world down a
 * wire. This is the other job — a world a person can read, a `grep` can find, `git diff` can show
 * and an agent can edit with nothing but a text editor. For that it has to be **stable**: the same
 * document must produce byte-identical text every time, or every save is a diff.
 *
 * Three things make it stable:
 *
 * - **Keys are sorted.** `TMap` iterates in insertion order, which is stable within a run but
 *   nobody's idea of a canonical file. Sorting is what makes two saves comparable.
 * - **Empty fields are dropped.** A record has thirty-odd fields and uses five; writing the other
 *   twenty-five as `""` and `[]` buries the five that matter. Anything dropped parses back to the
 *   same value, because that is what the struct defaults to.
 * - **Line endings are LF, and the file ends with one.** UE's pretty JSON writer emits CRLF on
 *   Windows, which makes the same document differ between machines.
 *
 * `FromText` deliberately does **not** resolve templates the way `UUWWorldSerializer::JsonToDocument`
 * does. A file that expanded its own templates on load would come back expanded on the next save,
 * and the author's document would be gone after one round trip.
 */
namespace UWWorldText
{
	/** `.uworld.json` — two dots on purpose, so a plain `.json` tool still knows what it is. */
	UWCREATOR_API extern const TCHAR* Extension;

	/** `<Project>/Content/Worlds`, the folder documents live in by default. */
	UWCREATOR_API FString DefaultFolder();

	/** `<Folder>/<Name>.uworld.json`, with any extension already on the name left alone. */
	UWCREATOR_API FString PathFor(const FString& DocumentName, const FString& Folder = FString());

	/** The name a path refers to: `Content/Worlds/bar.uworld.json` → `bar`. */
	UWCREATOR_API FString NameFor(const FString& Path);

	/** Canonical text for a document: sorted, pruned, LF, one trailing newline. */
	UWCREATOR_API FString ToText(const FUWWorldDocument& Document);

	/** Parses canonical text. Templates are left as the author wrote them. */
	UWCREATOR_API bool FromText(const FString& Text, FUWWorldDocument& OutDocument);

	UWCREATOR_API bool SaveToFile(const FUWWorldDocument& Document, const FString& Path);
	UWCREATOR_API bool LoadFromFile(const FString& Path, FUWWorldDocument& OutDocument);

	/** Every `*.uworld.json` in a folder, full paths, sorted so the list is the same every time. */
	UWCREATOR_API TArray<FString> FindDocuments(const FString& Folder = FString());

	/**
	 * Fills in missing actor IDs from the class name, and reports the ones that collide.
	 *
	 * Derived from the class and a running number rather than from a GUID or a pointer: an ID that
	 * changes between runs turns every save into a rewrite of the whole file, and makes a reference
	 * from another document meaningless.
	 */
	UWCREATOR_API bool EnsureStableIDs(FUWWorldDocument& Document, TArray<FString>& OutProblems);

	/** The name an actor of this class gets when it has no ID: `/Script/X.UWSwitch` → `UWSwitch`. */
	UWCREATOR_API FString ShortClassName(const FString& ClassPath);
}
