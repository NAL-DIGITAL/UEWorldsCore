// Copyright NALWorlds Team. All Rights Reserved.

#include "UEWorldsGameplay.h"

DEFINE_LOG_CATEGORY(LogUEWorldsGameplay);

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
