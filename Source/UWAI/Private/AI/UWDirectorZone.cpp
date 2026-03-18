// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWDirectorZone.h"
#include "AI/UWAIDirectorSubsystem.h"

AUWDirectorZone::AUWDirectorZone()
{
	bNetLoadOnClient = false; // Server-only
}

void AUWDirectorZone::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		if (UUWAIDirectorSubsystem* Director = GetWorld()->GetSubsystem<UUWAIDirectorSubsystem>())
		{
			Director->RegisterZone(this);
		}
	}
}

void AUWDirectorZone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		if (UUWAIDirectorSubsystem* Director = GetWorld()->GetSubsystem<UUWAIDirectorSubsystem>())
		{
			Director->UnregisterZone(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}
