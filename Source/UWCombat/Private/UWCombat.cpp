// Copyright NALWorlds Team. All Rights Reserved.

#include "UWCombat.h"

DEFINE_LOG_CATEGORY(LogUWCombat);

#define LOCTEXT_NAMESPACE "FUWCombatModule"

void FUWCombatModule::StartupModule()
{
	UE_LOG(LogUWCombat, Log, TEXT("UWCombat module started"));
}

void FUWCombatModule::ShutdownModule()
{
	UE_LOG(LogUWCombat, Log, TEXT("UWCombat module shutdown"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUWCombatModule, UWCombat)
