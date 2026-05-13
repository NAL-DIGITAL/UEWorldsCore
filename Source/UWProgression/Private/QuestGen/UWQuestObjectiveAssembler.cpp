// Copyright NALWorlds Team. All Rights Reserved.

#include "QuestGen/UWQuestObjectiveAssembler.h"

#include "GameFramework/Actor.h"
#include "HAL/CriticalSection.h"
#include "HAL/ThreadSafeCounter64.h"
#include "Internationalization/Internationalization.h"

#define LOCTEXT_NAMESPACE "UWQuestObjectiveAssembler"

namespace
{
	static FThreadSafeCounter64 GObjectiveCounter;
}

FName UUWQuestObjectiveAssembler::MakeObjectiveID(const FString& Prefix)
{
	// Monotonic counter — unique within a process run.
	const int64 N = GObjectiveCounter.Increment();
	return FName(*FString::Printf(TEXT("%s_%lld"), *Prefix, N));
}

FUWQuestObjective UUWQuestObjectiveAssembler::BuildKillObjective(FName EnemyType, int32 Count, FGameplayTag RegionTag)
{
	FUWQuestObjective Obj;
	Obj.ObjectiveID = MakeObjectiveID(TEXT("Kill"));
	Obj.Type = EUWObjectiveType::Kill;
	Obj.RequiredCount = FMath::Max(1, Count);
	Obj.Description = FText::Format(
		LOCTEXT("KillDesc", "Defeat {0} {1}"),
		FText::AsNumber(Obj.RequiredCount),
		FText::FromName(EnemyType));
	if (!EnemyType.IsNone())
	{
		Obj.TargetTags.AddTag(FGameplayTag::RequestGameplayTag(EnemyType, /*ErrorIfNotFound=*/ false));
	}
	if (RegionTag.IsValid())
	{
		Obj.TargetLocation = RegionTag;
	}
	return Obj;
}

FUWQuestObjective UUWQuestObjectiveAssembler::BuildGatherObjective(FName ItemTag, int32 Count)
{
	FUWQuestObjective Obj;
	Obj.ObjectiveID = MakeObjectiveID(TEXT("Gather"));
	Obj.Type = EUWObjectiveType::Collect;
	Obj.RequiredCount = FMath::Max(1, Count);
	Obj.Description = FText::Format(
		LOCTEXT("GatherDesc", "Collect {0} {1}"),
		FText::AsNumber(Obj.RequiredCount),
		FText::FromName(ItemTag));
	if (!ItemTag.IsNone())
	{
		Obj.TargetTags.AddTag(FGameplayTag::RequestGameplayTag(ItemTag, /*ErrorIfNotFound=*/ false));
	}
	return Obj;
}

FUWQuestObjective UUWQuestObjectiveAssembler::BuildDeliverObjective(FName ItemTag, AActor* TargetNPC)
{
	FUWQuestObjective Obj;
	Obj.ObjectiveID = MakeObjectiveID(TEXT("Deliver"));
	// Quest types enum has no "Deliver" — use Interact (talk-to + handoff).
	Obj.Type = EUWObjectiveType::Interact;
	Obj.RequiredCount = 1;

	const FText TargetName = TargetNPC
		? FText::FromString(TargetNPC->GetName())
		: LOCTEXT("UnknownNPC", "the recipient");

	Obj.Description = FText::Format(
		LOCTEXT("DeliverDesc", "Deliver {0} to {1}"),
		FText::FromName(ItemTag),
		TargetName);

	if (!ItemTag.IsNone())
	{
		Obj.TargetTags.AddTag(FGameplayTag::RequestGameplayTag(ItemTag, /*ErrorIfNotFound=*/ false));
	}
	if (TargetNPC)
	{
		Obj.TargetClass = TargetNPC->GetClass();
	}
	return Obj;
}

FUWQuestObjective UUWQuestObjectiveAssembler::BuildEscortObjective(AActor* NPC, FVector StartLoc, FVector EndLoc)
{
	FUWQuestObjective Obj;
	Obj.ObjectiveID = MakeObjectiveID(TEXT("Escort"));
	Obj.Type = EUWObjectiveType::Escort;
	Obj.RequiredCount = 1;

	const FText TargetName = NPC
		? FText::FromString(NPC->GetName())
		: LOCTEXT("UnknownEscort", "the traveler");

	Obj.Description = FText::Format(
		LOCTEXT("EscortDesc", "Escort {0} to their destination ({1} -> {2})"),
		TargetName,
		FText::FromString(StartLoc.ToCompactString()),
		FText::FromString(EndLoc.ToCompactString()));

	if (NPC)
	{
		Obj.TargetClass = NPC->GetClass();
	}
	return Obj;
}

FUWQuestObjective UUWQuestObjectiveAssembler::BuildInvestigateObjective(AActor* Target)
{
	FUWQuestObjective Obj;
	Obj.ObjectiveID = MakeObjectiveID(TEXT("Investigate"));
	Obj.Type = EUWObjectiveType::Location;
	Obj.RequiredCount = 1;

	const FText TargetName = Target
		? FText::FromString(Target->GetName())
		: LOCTEXT("UnknownInvestigate", "the disturbance");

	Obj.Description = FText::Format(
		LOCTEXT("InvestigateDesc", "Investigate {0}"),
		TargetName);

	if (Target)
	{
		Obj.TargetClass = Target->GetClass();
	}
	return Obj;
}

FUWQuestObjective UUWQuestObjectiveAssembler::BuildDefendObjective(AActor* Target, float DurationSeconds)
{
	FUWQuestObjective Obj;
	Obj.ObjectiveID = MakeObjectiveID(TEXT("Defend"));
	Obj.Type = EUWObjectiveType::Survive;
	Obj.RequiredCount = 1;
	Obj.TimeLimit = FMath::Max(0.f, DurationSeconds);

	const FText TargetName = Target
		? FText::FromString(Target->GetName())
		: LOCTEXT("UnknownDefend", "the position");

	Obj.Description = FText::Format(
		LOCTEXT("DefendDesc", "Defend {0} for {1} seconds"),
		TargetName,
		FText::AsNumber(FMath::FloorToInt(DurationSeconds)));

	if (Target)
	{
		Obj.TargetClass = Target->GetClass();
	}
	return Obj;
}

FUWQuestObjective UUWQuestObjectiveAssembler::BuildExploreObjective(FGameplayTag RegionTag)
{
	FUWQuestObjective Obj;
	Obj.ObjectiveID = MakeObjectiveID(TEXT("Explore"));
	Obj.Type = EUWObjectiveType::Location;
	Obj.RequiredCount = 1;
	Obj.TargetLocation = RegionTag;
	Obj.Description = FText::Format(
		LOCTEXT("ExploreDesc", "Explore {0}"),
		FText::FromString(RegionTag.IsValid() ? RegionTag.ToString() : TEXT("the area")));
	return Obj;
}

#undef LOCTEXT_NAMESPACE
