// Copyright NALWorlds Team. All Rights Reserved.

#include "Faction/UWFactionComponent.h"

#include "Faction/UWFactionMatrixSubsystem.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

UUWFactionComponent::UUWFactionComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UUWFactionComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UUWFactionComponent, FactionTag);
}

FGameplayTag UUWFactionComponent::GetActorFaction(const AActor* Actor)
{
    if (!IsValid(Actor))
    {
        return FGameplayTag::EmptyTag;
    }
    if (const UUWFactionComponent* Comp = Actor->FindComponentByClass<UUWFactionComponent>())
    {
        return Comp->FactionTag;
    }
    return FGameplayTag::EmptyTag;
}

bool UUWFactionComponent::AreActorsHostile(const AActor* A, const AActor* B)
{
    if (!IsValid(A) || !IsValid(B))
    {
        return false;
    }
    const FGameplayTag FactionA = GetActorFaction(A);
    const FGameplayTag FactionB = GetActorFaction(B);
    if (!FactionA.IsValid() || !FactionB.IsValid())
    {
        return false;
    }
    const UUWFactionMatrixSubsystem* FactionSys = UUWFactionMatrixSubsystem::Get(A);
    return FactionSys ? FactionSys->IsHostile(FactionA, FactionB) : false;
}

int32 UUWFactionComponent::GetReputationToward(const AActor* From, const AActor* Toward)
{
    if (!IsValid(From) || !IsValid(Toward))
    {
        return 0;
    }
    const FGameplayTag FactionFrom = GetActorFaction(From);
    const FGameplayTag FactionToward = GetActorFaction(Toward);
    if (!FactionFrom.IsValid() || !FactionToward.IsValid())
    {
        return 0;
    }
    const UUWFactionMatrixSubsystem* FactionSys = UUWFactionMatrixSubsystem::Get(From);
    return FactionSys ? FactionSys->GetReputation(FactionFrom, FactionToward) : 0;
}
