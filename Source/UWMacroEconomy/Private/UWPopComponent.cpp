// Copyright NALWorlds Team. All Rights Reserved.

#include "UWPopComponent.h"
#include "UWMacroEconomySubsystem.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

UUWPopComponent::UUWPopComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWPopComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWPopComponent, StrataTag);
	DOREPLIFETIME(UUWPopComponent, PopSize);
	DOREPLIFETIME(UUWPopComponent, Wealth);
}

void UUWPopComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UWorld* World = GetWorld())
	{
		if (UUWMacroEconomySubsystem* Eco = World->GetSubsystem<UUWMacroEconomySubsystem>())
		{
			Eco->RegisterPop(this);
		}
	}
}

void UUWPopComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UUWMacroEconomySubsystem* Eco = World->GetSubsystem<UUWMacroEconomySubsystem>())
		{
			Eco->UnregisterPop(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}
