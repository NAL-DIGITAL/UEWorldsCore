// Copyright NALWorlds Team. All Rights Reserved.
#include "Scene/UWSceneAnalyzer.h"
#include "Engine/World.h"

void UUWSceneAnalyzer::AnalyzeWorld(UWorld* World, FUWSceneTags& Out) const
{
    Out = FUWSceneTags();
    if (!World) return;
    // Sub-analyses wired in subsequent Phase 2 tasks (23-29).
}
