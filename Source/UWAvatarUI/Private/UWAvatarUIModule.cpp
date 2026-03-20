// Copyright NALWorlds Team. All Rights Reserved.

#include "UWAvatarUI.h"

DEFINE_LOG_CATEGORY(LogUWAvatarUI);

#define LOCTEXT_NAMESPACE "FUWAvatarUIModule"

void FUWAvatarUIModule::StartupModule()
{
	UE_LOG(LogUWAvatarUI, Log, TEXT("UWAvatarUI module started"));
}

void FUWAvatarUIModule::ShutdownModule()
{
	UE_LOG(LogUWAvatarUI, Log, TEXT("UWAvatarUI module shutdown"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUWAvatarUIModule, UWAvatarUI)
