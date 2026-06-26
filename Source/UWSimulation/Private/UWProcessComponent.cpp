// Copyright NALWorlds Team. All Rights Reserved.

#include "UWProcessComponent.h"
#include "UWProcessRuleSubsystem.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"

UUWProcessComponent::UUWProcessComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWProcessComponent::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (UUWProcessRuleSubsystem* Sub = World->GetSubsystem<UUWProcessRuleSubsystem>())
	{
		Sub->RegisterComponent(this);
	}

	for (const FGameplayTag& Tag : InitialProcesses)
	{
		if (Tag.IsValid())
		{
			StartProcess(Tag, 0.f);
		}
	}
}

void UUWProcessComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UUWProcessRuleSubsystem* Sub = World->GetSubsystem<UUWProcessRuleSubsystem>())
		{
			Sub->UnregisterComponent(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void UUWProcessComponent::StartProcess(FGameplayTag ProcessTag, float InitialValue)
{
	if (!ProcessTag.IsValid())
	{
		return;
	}

	if (FUWActiveProcess* Existing = FindActiveProcess(ProcessTag))
	{
		// Reset existing process to a fresh state with the requested initial value.
		Existing->CurrentValue = InitialValue;
		Existing->AccumulatedHours = 0.f;
		Existing->bTransitioned = false;
		return;
	}

	FUWActiveProcess Entry;
	Entry.ProcessTag = ProcessTag;
	Entry.CurrentValue = InitialValue;
	Entry.AccumulatedHours = 0.f;
	Entry.bTransitioned = false;
	ActiveProcesses.Add(Entry);
}

void UUWProcessComponent::StopProcess(FGameplayTag ProcessTag)
{
	ActiveProcesses.RemoveAll([&ProcessTag](const FUWActiveProcess& P)
	{
		return P.ProcessTag == ProcessTag;
	});
}

float UUWProcessComponent::GetProcessValue(FGameplayTag ProcessTag) const
{
	for (const FUWActiveProcess& P : ActiveProcesses)
	{
		if (P.ProcessTag == ProcessTag)
		{
			return P.CurrentValue;
		}
	}
	return 0.f;
}

void UUWProcessComponent::ApplyDelta(FGameplayTag ProcessTag, float Delta, float HoursDelta)
{
	if (FUWActiveProcess* P = FindActiveProcess(ProcessTag))
	{
		P->CurrentValue += Delta;
		P->AccumulatedHours += HoursDelta;
	}
}

void UUWProcessComponent::MarkTransitioned(FGameplayTag ProcessTag)
{
	if (FUWActiveProcess* P = FindActiveProcess(ProcessTag))
	{
		if (!P->bTransitioned)
		{
			P->bTransitioned = true;
			OnProcessTransition.Broadcast(ProcessTag);
		}
	}
}

FUWActiveProcess* UUWProcessComponent::FindActiveProcess(FGameplayTag ProcessTag)
{
	for (FUWActiveProcess& P : ActiveProcesses)
	{
		if (P.ProcessTag == ProcessTag)
		{
			return &P;
		}
	}
	return nullptr;
}
