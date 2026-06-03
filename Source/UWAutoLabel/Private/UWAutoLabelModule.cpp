// Copyright NALWorlds Team. All Rights Reserved.

#include "UWAutoLabel.h"

DEFINE_LOG_CATEGORY(LogUWAutoLabel);

void FUWAutoLabelModule::StartupModule()
{
    UE_LOG(LogUWAutoLabel, Log, TEXT("UWAutoLabel module started"));
}

void FUWAutoLabelModule::ShutdownModule()
{
    UE_LOG(LogUWAutoLabel, Log, TEXT("UWAutoLabel module shut down"));
}

IMPLEMENT_MODULE(FUWAutoLabelModule, UWAutoLabel)
