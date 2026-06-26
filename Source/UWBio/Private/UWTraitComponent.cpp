// Copyright NALWorlds Team. All Rights Reserved.

#include "UWTraitComponent.h"

#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

#include "Core/UWGameplayMessageSubsystem.h"
#include "Core/UWSimulationTags.h"

UUWTraitComponent::UUWTraitComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWTraitComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UUWTraitComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWTraitComponent, ActiveTraits);
}

void UUWTraitComponent::AddTrait(FGameplayTag TraitTag)
{
	if (!TraitTag.IsValid())
	{
		return;
	}

	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		// Server-authoritative; clients receive via replication.
		return;
	}

	if (ActiveTraits.Contains(TraitTag))
	{
		return; // idempotent
	}

	ActiveTraits.Add(TraitTag);
	OnTraitAdded.Broadcast(TraitTag);
	BroadcastTraitAdded(TraitTag);
}

void UUWTraitComponent::RemoveTrait(FGameplayTag TraitTag)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}

	const int32 Removed = ActiveTraits.Remove(TraitTag);
	if (Removed > 0)
	{
		OnTraitRemoved.Broadcast(TraitTag);
	}
}

bool UUWTraitComponent::HasTrait(FGameplayTag TraitTag) const
{
	return ActiveTraits.Contains(TraitTag);
}

void UUWTraitComponent::GetTraits(TArray<FGameplayTag>& OutTraits) const
{
	OutTraits = ActiveTraits;
}

void UUWTraitComponent::BroadcastTraitAdded(FGameplayTag TraitTag) const
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	UUWGameplayMessageSubsystem* Bus = UUWGameplayMessageSubsystem::Get(Owner);
	if (!Bus)
	{
		return;
	}

	FUWGameplayMessage Msg;
	Msg.Channel = UWTags::Event_TraitAdded;
	Msg.Source = Owner;
	Msg.Target = Owner;
	Msg.Value = 1.0f;
	Msg.Location = Owner->GetActorLocation();
	Msg.ContextTags.AddTag(TraitTag);

	Bus->BroadcastMessage(UWTags::Event_TraitAdded, Msg);
}
