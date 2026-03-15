// Copyright NALWorlds Team. All Rights Reserved.

#include "UWProgression.h"

DEFINE_LOG_CATEGORY(LogUWProgression);

#define LOCTEXT_NAMESPACE "FUWProgressionModule"

void FUWProgressionModule::StartupModule()
{
	UE_LOG(LogUWProgression, Log, TEXT("UWProgression module started"));
}

void FUWProgressionModule::ShutdownModule()
{
	UE_LOG(LogUWProgression, Log, TEXT("UWProgression module shutdown"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUWProgressionModule, UWProgression)
