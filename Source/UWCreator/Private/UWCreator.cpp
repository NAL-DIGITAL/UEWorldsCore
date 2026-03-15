// Copyright NALWorlds Team. All Rights Reserved.

#include "UWCreator.h"

DEFINE_LOG_CATEGORY(LogUWCreator);

#define LOCTEXT_NAMESPACE "FUWCreatorModule"

void FUWCreatorModule::StartupModule()
{
	UE_LOG(LogUWCreator, Log, TEXT("UWCreator module started"));
}

void FUWCreatorModule::ShutdownModule()
{
	UE_LOG(LogUWCreator, Log, TEXT("UWCreator module shutdown"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUWCreatorModule, UWCreator)
