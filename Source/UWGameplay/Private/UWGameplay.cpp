// Copyright NALWorlds Team. All Rights Reserved.

#include "UWGameplay.h"

DEFINE_LOG_CATEGORY(LogUWGameplay);

#define LOCTEXT_NAMESPACE "FUWGameplayModule"

void FUWGameplayModule::StartupModule()
{
	UE_LOG(LogUWGameplay, Log, TEXT("UWGameplay module started"));
}

void FUWGameplayModule::ShutdownModule()
{
	UE_LOG(LogUWGameplay, Log, TEXT("UWGameplay module shutdown"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUWGameplayModule, UWGameplay)
