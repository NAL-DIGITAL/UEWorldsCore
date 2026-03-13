// Copyright NALWorlds Team. All Rights Reserved.

#include "UEWorldsCore.h"

DEFINE_LOG_CATEGORY(LogUEWorldsCore);

#define LOCTEXT_NAMESPACE "FUEWorldsCoreModule"

void FUEWorldsCoreModule::StartupModule()
{
	UE_LOG(LogUEWorldsCore, Log, TEXT("UEWorldsCore module starting"));
}

void FUEWorldsCoreModule::ShutdownModule()
{
	UE_LOG(LogUEWorldsCore, Log, TEXT("UEWorldsCore module shutting down"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUEWorldsCoreModule, UEWorldsCore)
