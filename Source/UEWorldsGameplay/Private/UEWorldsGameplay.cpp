// Copyright NALWorlds Team. All Rights Reserved.

#include "UEWorldsGameplay.h"

DEFINE_LOG_CATEGORY(LogUEWorldsGameplay);
DEFINE_LOG_CATEGORY(LogUWInventory);
DEFINE_LOG_CATEGORY(LogUWQuests);
DEFINE_LOG_CATEGORY(LogUWSocial);
DEFINE_LOG_CATEGORY(LogUWGameModes);
DEFINE_LOG_CATEGORY(LogUWEnvironment);

#define LOCTEXT_NAMESPACE "FUEWorldsGameplayModule"

void FUEWorldsGameplayModule::StartupModule()
{
	UE_LOG(LogUEWorldsGameplay, Log, TEXT("UEWorldsGameplay module started"));
}

void FUEWorldsGameplayModule::ShutdownModule()
{
	UE_LOG(LogUEWorldsGameplay, Log, TEXT("UEWorldsGameplay module shutdown"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUEWorldsGameplayModule, UEWorldsGameplay)
