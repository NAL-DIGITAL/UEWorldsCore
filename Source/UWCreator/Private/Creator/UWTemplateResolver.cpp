// Copyright NALWorlds Team. All Rights Reserved.

#include "Creator/UWTemplateResolver.h"

void FUWTemplateResolver::ResolveAll(FUWWorldDocument& Document)
{
	TMap<FString, FUWActorRecord> TemplateMap = BuildTemplateMap(Document.Actors);

	for (FUWActorRecord& Actor : Document.Actors)
	{
		if (!Actor.bIsTemplate && !Actor.TemplateID.IsEmpty())
		{
			Actor = Resolve(Actor, TemplateMap);
		}
	}
}

TMap<FString, FUWActorRecord> FUWTemplateResolver::BuildTemplateMap(const TArray<FUWActorRecord>& Actors)
{
	TMap<FString, FUWActorRecord> Map;
	for (const FUWActorRecord& Actor : Actors)
	{
		if (Actor.bIsTemplate && !Actor.ActorID.IsEmpty())
		{
			Map.Add(Actor.ActorID, Actor);
		}
	}
	return Map;
}

FUWActorRecord FUWTemplateResolver::Resolve(
	const FUWActorRecord& Record,
	const TMap<FString, FUWActorRecord>& TemplateMap)
{
	if (Record.TemplateID.IsEmpty())
	{
		return Record;
	}

	// Walk the template chain to collect inheritance stack (child → ... → root)
	TArray<const FUWActorRecord*> Chain;
	FString CurrentTemplateID = Record.TemplateID;
	TSet<FString> Visited;

	for (int32 Depth = 0; Depth < MaxInheritanceDepth && !CurrentTemplateID.IsEmpty(); ++Depth)
	{
		if (Visited.Contains(CurrentTemplateID))
		{
			UE_LOG(LogTemp, Warning, TEXT("FUWTemplateResolver: Circular template reference detected at '%s'"), *CurrentTemplateID);
			break;
		}
		Visited.Add(CurrentTemplateID);

		const FUWActorRecord* Template = TemplateMap.Find(CurrentTemplateID);
		if (!Template)
		{
			UE_LOG(LogTemp, Warning, TEXT("FUWTemplateResolver: Template '%s' not found"), *CurrentTemplateID);
			break;
		}

		Chain.Add(Template);
		CurrentTemplateID = Template->TemplateID;
	}

	// Build result: the instance is the strongest layer, then the template it names, then the one
	// that template names, and so on out to the root.
	//
	// The order is the opposite of what it looks like it should be because ApplyInheritance only
	// *fills in* what is missing — it never overwrites. So whoever goes on first wins. Applying the
	// root first and the instance last meant the root beat every override placed on top of it:
	// an instance that set Cooldown=2 still came out with the template's 0.5.
	FUWActorRecord Result;

	ApplyInheritance(Result, Record);

	// Chain is child -> ... -> root, which is already strongest-first for a fill.
	for (const FUWActorRecord* Template : Chain)
	{
		ApplyInheritance(Result, *Template);
	}

	// Preserve instance identity (never inherit ID, location, template fields)
	Result.ActorID = Record.ActorID;
	Result.DisplayName = Record.DisplayName.IsEmpty() ? Result.DisplayName : Record.DisplayName;
	Result.Location = Record.Location;
	Result.Rotation = Record.Rotation;
	Result.Scale = Record.Scale.IsNearlyZero() ? Result.Scale : Record.Scale;
	Result.ParentActorID = Record.ParentActorID;
	Result.FolderPath = Record.FolderPath;
	Result.SpawnPriority = Record.SpawnPriority;
	Result.bIsTemplate = false;

	// Copy modifier maps from the instance for application
	Result.RelativeModifiers = Record.RelativeModifiers;
	Result.ProportionalModifiers = Record.ProportionalModifiers;
	Result.ExtendTags = Record.ExtendTags;
	Result.DeleteTags = Record.DeleteTags;

	// Apply CDDA-style modifiers in order: relative → proportional → tags
	ApplyRelativeModifiers(Result);
	ApplyProportionalModifiers(Result);
	ApplyTagModifiers(Result);

	// Clear template fields from resolved record (it's now a standalone actor)
	Result.TemplateID.Empty();
	Result.RelativeModifiers.Empty();
	Result.ProportionalModifiers.Empty();
	Result.ExtendTags = FGameplayTagContainer();
	Result.DeleteTags = FGameplayTagContainer();

	return Result;
}

void FUWTemplateResolver::ApplyInheritance(FUWActorRecord& Result, const FUWActorRecord& Base)
{
	// ClassPath: use base if result is empty
	if (Result.ClassPath.IsEmpty())
	{
		Result.ClassPath = Base.ClassPath;
	}

	// Properties: base first, then overrides on top
	for (const auto& Pair : Base.Properties)
	{
		if (!Result.Properties.Contains(Pair.Key))
		{
			Result.Properties.Add(Pair.Key, Pair.Value);
		}
	}

	// Components: merge by name
	for (const FUWComponentRecord& BaseComp : Base.Components)
	{
		bool bFound = false;
		for (FUWComponentRecord& ResultComp : Result.Components)
		{
			if (ResultComp.ComponentName == BaseComp.ComponentName)
			{
				// Merge properties (result overrides base)
				for (const auto& Pair : BaseComp.Properties)
				{
					if (!ResultComp.Properties.Contains(Pair.Key))
					{
						ResultComp.Properties.Add(Pair.Key, Pair.Value);
					}
				}
				bFound = true;
				break;
			}
		}
		if (!bFound)
		{
			Result.Components.Add(BaseComp);
		}
	}

	// Tags: merge (union)
	Result.Tags.AppendTags(Base.Tags);
}

void FUWTemplateResolver::ApplyRelativeModifiers(FUWActorRecord& Record)
{
	for (const auto& Pair : Record.RelativeModifiers)
	{
		if (FUWPropertyValue* Prop = Record.Properties.Find(Pair.Key))
		{
			if (Prop->Type == TEXT("float"))
			{
				const float CurrentVal = Prop->GetFloat();
				*Prop = FUWPropertyValue::FromFloat(CurrentVal + Pair.Value);
			}
			else if (Prop->Type == TEXT("int"))
			{
				const int32 CurrentVal = Prop->GetInt();
				*Prop = FUWPropertyValue::FromInt(CurrentVal + FMath::RoundToInt32(Pair.Value));
			}
		}
	}
}

void FUWTemplateResolver::ApplyProportionalModifiers(FUWActorRecord& Record)
{
	for (const auto& Pair : Record.ProportionalModifiers)
	{
		if (FUWPropertyValue* Prop = Record.Properties.Find(Pair.Key))
		{
			if (Prop->Type == TEXT("float"))
			{
				const float CurrentVal = Prop->GetFloat();
				*Prop = FUWPropertyValue::FromFloat(CurrentVal * Pair.Value);
			}
			else if (Prop->Type == TEXT("int"))
			{
				const int32 CurrentVal = Prop->GetInt();
				*Prop = FUWPropertyValue::FromInt(FMath::RoundToInt32(CurrentVal * Pair.Value));
			}
		}
	}
}

void FUWTemplateResolver::ApplyTagModifiers(FUWActorRecord& Record)
{
	// Extend: add tags
	Record.Tags.AppendTags(Record.ExtendTags);

	// Delete: remove tags
	Record.Tags.RemoveTags(Record.DeleteTags);
}
