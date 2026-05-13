// Copyright NALWorlds Team. All Rights Reserved.

#include "FogOfWar/UWFogRevealerComponent.h"
#include "FogOfWar/UWFogOfWarSubsystem.h"
#include "UWGameplay.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GenericTeamAgentInterface.h"

UUWFogRevealerComponent::UUWFogRevealerComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWFogRevealerComponent::BeginPlay()
{
	Super::BeginPlay();
	if (bAutoStartRevealing)
	{
		RegisterRevealer();
	}
}

void UUWFogRevealerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnregisterRevealer();
	Super::EndPlay(EndPlayReason);
}

void UUWFogRevealerComponent::RegisterRevealer()
{
	if (RegisteredHandle != 0)
	{
		Refresh();
		return;
	}

	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return;
	}

	UUWFogOfWarSubsystem* Sub = World->GetSubsystem<UUWFogOfWarSubsystem>();
	if (!Sub)
	{
		UE_LOG(LogUWGameplay, Verbose,
			TEXT("UWFogRevealerComponent: no FogOfWar subsystem in world '%s'"),
			*World->GetName());
		return;
	}
	CachedSubsystem = Sub;

	FUWFogRevealer Rev(Owner, RevealRadius, ResolveTeamID(), bRevealsForever, bRevealsTerrain);
	RegisteredHandle = Sub->RegisterRevealer(Rev);
}

void UUWFogRevealerComponent::UnregisterRevealer()
{
	if (RegisteredHandle == 0)
	{
		return;
	}
	if (UUWFogOfWarSubsystem* Sub = CachedSubsystem.Get())
	{
		Sub->UnregisterRevealerByHandle(RegisteredHandle);
	}
	RegisteredHandle = 0;
}

void UUWFogRevealerComponent::Refresh()
{
	if (RegisteredHandle == 0)
	{
		RegisterRevealer();
		return;
	}
	if (UUWFogOfWarSubsystem* Sub = CachedSubsystem.Get())
	{
		Sub->UpdateRevealer(RegisteredHandle, RevealRadius, ResolveTeamID());
	}
}

int32 UUWFogRevealerComponent::ResolveTeamID() const
{
	if (TeamIDOverride >= 0)
	{
		return TeamIDOverride;
	}
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return 0;
	}
	if (IGenericTeamAgentInterface* TeamIface = Cast<IGenericTeamAgentInterface>(Owner))
	{
		const FGenericTeamId TeamId = TeamIface->GetGenericTeamId();
		return static_cast<int32>(TeamId.GetId());
	}
	return 0;
}
