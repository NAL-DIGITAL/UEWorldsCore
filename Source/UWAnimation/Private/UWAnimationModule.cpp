// Copyright NALWorlds Team. All Rights Reserved.

#include "UWAnimationModule.h"

DEFINE_LOG_CATEGORY(LogUWAnimation);

#define LOCTEXT_NAMESPACE "FUWAnimationModule"

void FUWAnimationModule::StartupModule()
{
	UE_LOG(LogUWAnimation, Log, TEXT("UWAnimation module started"));
}

void FUWAnimationModule::ShutdownModule()
{
	UE_LOG(LogUWAnimation, Log, TEXT("UWAnimation module shutdown"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUWAnimationModule, UWAnimation)
