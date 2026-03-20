// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creator/UWWorldFormat.h"

/**
 * FUWTemplateResolver — resolves template inheritance for actor records.
 *
 * CDDA-style 5 modifiers:
 * 1. Direct property override (instance Properties override template Properties)
 * 2. Relative modifier: adds delta to numeric property values
 * 3. Proportional modifier: multiplies numeric property values
 * 4. Extend tags: appends tags to the resolved tag container
 * 5. Delete tags: removes tags from the resolved tag container
 *
 * Template chains are supported (A inherits B inherits C, max depth 16).
 * Pure static utility — no UCLASS, no state.
 */
struct UWCREATOR_API FUWTemplateResolver
{
	/** Resolve all non-template actors in a document against its template map.
	 *  Modifies Actors in-place. Templates are NOT removed from the array. */
	static void ResolveAll(FUWWorldDocument& Document);

	/** Resolve a single actor record against its template chain.
	 *  Returns a fully-resolved copy with all inheritance applied. */
	static FUWActorRecord Resolve(
		const FUWActorRecord& Record,
		const TMap<FString, FUWActorRecord>& TemplateMap);

	/** Build template lookup map from a document's actor array. */
	static TMap<FString, FUWActorRecord> BuildTemplateMap(const TArray<FUWActorRecord>& Actors);

private:
	static constexpr int32 MaxInheritanceDepth = 16;

	/** Apply base template fields to result (properties, tags, class, components). */
	static void ApplyInheritance(FUWActorRecord& Result, const FUWActorRecord& Base);

	/** Apply relative (additive) modifiers to numeric properties. */
	static void ApplyRelativeModifiers(FUWActorRecord& Record);

	/** Apply proportional (multiplicative) modifiers to numeric properties. */
	static void ApplyProportionalModifiers(FUWActorRecord& Record);

	/** Apply tag extend/delete modifiers. */
	static void ApplyTagModifiers(FUWActorRecord& Record);
};
