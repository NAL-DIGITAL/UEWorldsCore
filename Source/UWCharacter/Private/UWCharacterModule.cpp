// Copyright NALWorlds Team. All Rights Reserved.

#include "UWCharacterModule.h"

DEFINE_LOG_CATEGORY(LogUWCharacter);

#define LOCTEXT_NAMESPACE "FUWCharacterModule"

void FUWCharacterModule::StartupModule()
{
	UE_LOG(LogUWCharacter, Log, TEXT("UWCharacter module started"));
}

void FUWCharacterModule::ShutdownModule()
{
	UE_LOG(LogUWCharacter, Log, TEXT("UWCharacter module shutdown"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUWCharacterModule, UWCharacter)
