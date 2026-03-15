// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

// Legacy module — all code moved to domain modules (UWCharacter, UWCombat, etc.)
DECLARE_LOG_CATEGORY_EXTERN(LogUEWorldsGameplay, Log, All);

class FUEWorldsGameplayModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
