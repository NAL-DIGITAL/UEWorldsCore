// Copyright NALWorlds Team. All Rights Reserved.

#include "UWAutoLabel.h"
#include "UWAutoLabelConsole.h"
#include "UWAutoLabelSettings.h"
#include "Engine/Engine.h"
#include "Cascade/UWCascadeOrchestrator.h"
#include "TagProfile/UWAxisDefinitions.h"
#include "Stages/UWStage0ZeroCost.h"
#include "Stages/UWStage1WholeMeshVision.h"
#include "Stages/UWStage2RichVision.h"
#include "Stages/UWStage3PartLevel.h"
#include "Stages/UWStage5BehaviorInference.h"
#include "Stages/UWStage6Validation.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY(LogUWAutoLabel);

namespace { static TArray<IConsoleObject*> GConsoleHandles; }

void FUWAutoLabelModule::StartupModule()
{
    UE_LOG(LogUWAutoLabel, Log, TEXT("UWAutoLabel module started"));

    FCoreDelegates::OnPostEngineInit.AddLambda([]()
    {
        if (!GEngine) return;
        UUWCascadeOrchestrator* Orch = GEngine->GetEngineSubsystem<UUWCascadeOrchestrator>();
        if (!Orch) return;
        Orch->ResetStages();
        Orch->RegisterStage(NewObject<UUWStage0ZeroCost>(Orch));
        Orch->RegisterStageRequiringAxis(NewObject<UUWStage1WholeMeshVision>(Orch), UWAutoLabelAxes::Taxonomy);
        const UUWAutoLabelSettings* Settings = GetDefault<UUWAutoLabelSettings>();
        if (Settings && Settings->bEnableStage2)
        {
            Orch->RegisterStageRequiringAxis(
                NewObject<UUWStage2RichVision>(Orch),
                UWAutoLabelAxes::Function);
        }
        if (Settings && Settings->bEnableStage3)
        {
            Orch->RegisterStageRequiringAxis(
                NewObject<UUWStage3PartLevel>(Orch),
                UWAutoLabelAxes::Affordance);
        }
        Orch->RegisterStage(NewObject<UUWStage5BehaviorInference>(Orch));
        Orch->RegisterStage(NewObject<UUWStage6Validation>(Orch));
        UWAutoLabelConsole::Register(GConsoleHandles);
    });
}

void FUWAutoLabelModule::ShutdownModule()
{
    UWAutoLabelConsole::Unregister(GConsoleHandles);
    UE_LOG(LogUWAutoLabel, Log, TEXT("UWAutoLabel module shut down"));
}

IMPLEMENT_MODULE(FUWAutoLabelModule, UWAutoLabel)
