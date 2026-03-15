// Copyright NALWorlds Team. All Rights Reserved.

#include "UWEnvironment.h"

DEFINE_LOG_CATEGORY(LogUWEnvironment);

#define LOCTEXT_NAMESPACE "FUWEnvironmentModule"

void FUWEnvironmentModule::StartupModule()
{
	UE_LOG(LogUWEnvironment, Log, TEXT("UWEnvironment module started"));
}

void FUWEnvironmentModule::ShutdownModule()
{
	UE_LOG(LogUWEnvironment, Log, TEXT("UWEnvironment module shutdown"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUWEnvironmentModule, UWEnvironment)
