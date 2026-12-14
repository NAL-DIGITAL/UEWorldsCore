// Copyright NALWorlds Team. All Rights Reserved.

#include "UWCreatorToolset.h"

#include "Modules/ModuleInterface.h"
#include "Modules/ModuleManager.h"
#include "ToolsetRegistry/UToolsetRegistry.h"

class FUWCreatorToolsetModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		UToolsetRegistry::RegisterToolsetClass(UUWCreatorToolset::StaticClass());
	}

	virtual void ShutdownModule() override
	{
		UToolsetRegistry::UnregisterToolsetClass(UUWCreatorToolset::StaticClass());
	}
};

IMPLEMENT_MODULE(FUWCreatorToolsetModule, UWCreatorToolset)
