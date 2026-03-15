// Copyright NALWorlds Team. All Rights Reserved.

#include "UWSocial.h"

DEFINE_LOG_CATEGORY(LogUWSocial);

#define LOCTEXT_NAMESPACE "FUWSocialModule"

void FUWSocialModule::StartupModule()
{
	UE_LOG(LogUWSocial, Log, TEXT("UWSocial module started"));
}

void FUWSocialModule::ShutdownModule()
{
	UE_LOG(LogUWSocial, Log, TEXT("UWSocial module shutdown"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUWSocialModule, UWSocial)
