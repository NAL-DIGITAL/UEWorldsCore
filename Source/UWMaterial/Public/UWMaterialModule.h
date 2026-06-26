// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

/**
 * UWMaterial — material definition + registry + ThermoForge bridge.
 *
 * Provides:
 *   - UUWMaterialDef: data-driven physical/chemical properties (CDDA-inspired)
 *   - UUWMaterialRegistry: GameInstanceSubsystem tag → def lookup
 *   - UUWMaterialComponent: per-actor material tag + replicated state
 *   - UUWThermalMaterialComponent: queries ThermoForge and fires phase transitions
 *
 * See docs/architecture/universal-simulation-architecture.md section 6.4.
 */
class FUWMaterialModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
