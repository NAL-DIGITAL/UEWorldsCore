// Copyright NALWorlds Team. All Rights Reserved.

#include "UWAvatar.h"

DEFINE_LOG_CATEGORY(LogUWAvatar);

#define LOCTEXT_NAMESPACE "FUWAvatarModule"

void FUWAvatarModule::StartupModule()
{
	UE_LOG(LogUWAvatar, Log, TEXT("UWAvatar module started"));
}

void FUWAvatarModule::ShutdownModule()
{
	UE_LOG(LogUWAvatar, Log, TEXT("UWAvatar module shutdown"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUWAvatarModule, UWAvatar)
