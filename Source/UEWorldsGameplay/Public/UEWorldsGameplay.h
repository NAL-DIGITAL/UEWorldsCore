// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

DECLARE_LOG_CATEGORY_EXTERN(LogUEWorldsGameplay, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogUWInventory, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogUWQuests, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogUWSocial, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogUWGameModes, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogUWEnvironment, Log, All);

class FUEWorldsGameplayModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
