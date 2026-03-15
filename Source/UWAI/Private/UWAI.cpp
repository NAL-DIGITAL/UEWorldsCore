// Copyright NALWorlds Team. All Rights Reserved.

#include "UWAI.h"

DEFINE_LOG_CATEGORY(LogUWAI);

#define LOCTEXT_NAMESPACE "FUWAIModule"

void FUWAIModule::StartupModule()
{
	UE_LOG(LogUWAI, Log, TEXT("UWAI module started"));
}

void FUWAIModule::ShutdownModule()
{
	UE_LOG(LogUWAI, Log, TEXT("UWAI module shutdown"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUWAIModule, UWAI)
