// Copyright NALWorlds Team. All Rights Reserved.

#include "UWObjects.h"

DEFINE_LOG_CATEGORY(LogUWObjects);

#define LOCTEXT_NAMESPACE "FUWObjectsModule"

void FUWObjectsModule::StartupModule()
{
	UE_LOG(LogUWObjects, Log, TEXT("UWObjects module started"));
}

void FUWObjectsModule::ShutdownModule()
{
	UE_LOG(LogUWObjects, Log, TEXT("UWObjects module shutdown"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUWObjectsModule, UWObjects)
