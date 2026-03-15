// Copyright NALWorlds Team. All Rights Reserved.

#include "UWInventory.h"

DEFINE_LOG_CATEGORY(LogUWInventory);

#define LOCTEXT_NAMESPACE "FUWInventoryModule"

void FUWInventoryModule::StartupModule()
{
	UE_LOG(LogUWInventory, Log, TEXT("UWInventory module started"));
}

void FUWInventoryModule::ShutdownModule()
{
	UE_LOG(LogUWInventory, Log, TEXT("UWInventory module shutdown"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUWInventoryModule, UWInventory)
