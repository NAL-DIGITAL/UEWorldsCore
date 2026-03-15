// Copyright NALWorlds Team. All Rights Reserved.

#include "GFRemoteControlModule.h"

#define LOCTEXT_NAMESPACE "FGFRemoteControlModule"

void FGFRemoteControlModule::StartupModule()
{
	UE_LOG(LogTemp, Log, TEXT("GFRemoteControl: Module started"));
}

void FGFRemoteControlModule::ShutdownModule()
{
	UE_LOG(LogTemp, Log, TEXT("GFRemoteControl: Module shutdown"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FGFRemoteControlModule, GFRemoteControl)
