// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

/**
 * UWPsych — psychological simulation module.
 *
 * Implements two AttributeSets and two ActorComponents on top of the universal
 * simulation foundation (see docs/architecture/universal-simulation-architecture.md
 * sections 6.6 and 6.7):
 *
 *   - UUWPersonalityAttributeSet   : Big Five OCEAN traits (5 attributes, 0-100).
 *   - UUWEmotionAttributeSet       : Plutchik 8 primary emotions (8 attributes, 0-100).
 *   - UUWPersonalityComponent      : trait queries + Wildermyth-style compatibility.
 *   - UUWEmotionComponent          : GAMYGDALA-style OCC appraisal pipeline.
 */
class FUWPsychModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
