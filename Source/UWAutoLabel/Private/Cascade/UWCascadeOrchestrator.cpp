// Copyright NALWorlds Team. All Rights Reserved.

#include "Cascade/UWCascadeOrchestrator.h"
#include "Cascade/UWConfidenceGate.h"
#include "UWAutoLabel.h"

void UUWCascadeOrchestrator::RegisterStage(TScriptInterface<IUWStageRunner> Runner)
{
    FUWStageEntry Entry;
    Entry.Runner = Runner;
    Stages.Add(Entry);
}

void UUWCascadeOrchestrator::RegisterStageRequiringAxis(TScriptInterface<IUWStageRunner> Runner, FName Axis)
{
    FUWStageEntry Entry;
    Entry.Runner = Runner;
    Entry.GateAxes.Add(Axis);
    Stages.Add(Entry);
}

void UUWCascadeOrchestrator::ResetStages()
{
    Stages.Empty();
}

void UUWCascadeOrchestrator::RunCascade(FUWTagProfile& InOutProfile, const FUWStageContext& Context)
{
    for (const FUWStageEntry& Entry : Stages)
    {
        IUWStageRunner* Runner = Entry.Runner ? Cast<IUWStageRunner>(Entry.Runner.GetObject()) : nullptr;
        if (!Runner) continue;

        const bool bGateAllowsRun =
            Entry.GateAxes.IsEmpty() ||
            FUWConfidenceGate::AnyNeedsAdvance(InOutProfile, Entry.GateAxes, Context.GateThresholds);

        if (!bGateAllowsRun)
        {
            UE_LOG(LogUWAutoLabel, Verbose, TEXT("Skipped stage %s (gate closed)"),
                *Runner->GetStageId().ToString());
            continue;
        }

        const double T0 = FPlatformTime::Seconds();
        const FUWStageResult Result = Runner->Run(InOutProfile, Context);
        const double Elapsed = (FPlatformTime::Seconds() - T0) * 1000.0;
        UE_LOG(LogUWAutoLabel, Verbose, TEXT("Stage %s -> %d (%.1f ms)"),
            *Runner->GetStageId().ToString(),
            static_cast<int32>(Result.Status), Elapsed);
    }
}
