// Copyright NALWorlds Team. All Rights Reserved.

#include "Cascade/UWCascadeOrchestrator.h"
#include "Cascade/UWConfidenceGate.h"
#include "Capture/UWCaptureCache.h"
#include "TagProfile/UWTagProfileStore.h"
#include "UWAutoLabel.h"
#include "Stages/UWVisionLocalAdapter.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Features/IModularFeatures.h"
#include "UWAutoLabelSettings.h"
#include "Stages/UWStage0ZeroCost.h"
#include "Stages/UWStage1WholeMeshVision.h"
#include "Stages/UWStage2RichVision.h"
#include "Stages/UWStage3PartLevel.h"
#include "Stages/UWStage5BehaviorInference.h"
#include "Stages/UWStage6Validation.h"
#include "TagProfile/UWAxisDefinitions.h"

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

bool UUWCascadeOrchestrator::IsStageRegistered(FName StageId) const
{
    for (const FUWStageEntry& Entry : Stages)
    {
        IUWStageRunner* Runner = Entry.Runner
            ? Cast<IUWStageRunner>(Entry.Runner.GetObject())
            : nullptr;
        if (Runner && Runner->GetStageId() == StageId)
        {
            return true;
        }
    }
    return false;
}

FUWCascadeRunResult UUWCascadeOrchestrator::RunCascade(FUWTagProfile& InOutProfile, FUWStageContext& Context)
{
    FUWCascadeRunResult RunResult;

    // Phase 2 Task 34 — short-circuit when the share-cache has a hit for this
    // profile's content hash. We skip every stage and merge the cached profile
    // straight into InOutProfile.
    if (UUWTagProfileStore* Store = GEngine
            ? GEngine->GetEngineSubsystem<UUWTagProfileStore>() : nullptr)
    {
        FUWTagProfile FromCache;
        if (Store->TryShareCacheLookup(InOutProfile.ContentHash, FromCache))
        {
            InOutProfile = MoveTemp(FromCache);
            RunResult.bUsedShareCache = true;
            UE_LOG(LogUWAutoLabel, Verbose,
                TEXT("Cascade short-circuited via share-cache hit for hash %s"),
                *InOutProfile.ContentHash);
            return RunResult;
        }
    }

    // Ensure a shared capture cache exists so downstream stages can pull views.
    if (!Context.Captures.IsValid())
    {
        Context.Captures = MakeShared<FUWCaptureCache>();
    }

    // If we have a mesh + world and the cache hasn't been populated for this
    // profile yet, render the mesh and seed the cache.
    if (UStaticMesh* Mesh = Context.Mesh.Get())
    {
        if (UWorld* World = Context.World.Get())
        {
            const bool bAlreadyCached =
                Context.Captures->Get(InOutProfile.ContentHash) != nullptr;
            if (!bAlreadyCached)
            {
                const FName FeatureName = IUWLocalVisionClassifierFeature::GetModularFeatureName();
                IModularFeatures& Features = IModularFeatures::Get();
                if (Features.IsModularFeatureAvailable(FeatureName))
                {
                    const IUWLocalVisionClassifierFeature& LocalVision =
                        Features.GetModularFeature<IUWLocalVisionClassifierFeature>(FeatureName);
                    TArray<FUWCachedView> Views;
                    if (LocalVision.CaptureMeshViews(World, Mesh, Views))
                    {
                        Context.Captures->Put(InOutProfile.ContentHash, MoveTemp(Views));
                    }
                }
            }
        }
    }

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
        FUWStageResult Result = Runner->Run(InOutProfile, Context);
        const double Elapsed = (FPlatformTime::Seconds() - T0) * 1000.0;
        if (Result.LatencyMs <= 0.f)
        {
            Result.LatencyMs = static_cast<float>(Elapsed);
        }
        UE_LOG(LogUWAutoLabel, Verbose, TEXT("Stage %s -> %d (%.1f ms)"),
            *Runner->GetStageId().ToString(),
            static_cast<int32>(Result.Status), Elapsed);
        RunResult.StageResults.Add(MoveTemp(Result));
    }

    return RunResult;
}

void UUWCascadeOrchestrator::RegisterDefaultStages()
{
    ResetStages();

    RegisterStage(NewObject<UUWStage0ZeroCost>(this));
    RegisterStageRequiringAxis(NewObject<UUWStage1WholeMeshVision>(this), UWAutoLabelAxes::Taxonomy);

    const UUWAutoLabelSettings* Settings = GetDefault<UUWAutoLabelSettings>();
    if (Settings && Settings->bEnableStage2)
    {
        RegisterStageRequiringAxis(NewObject<UUWStage2RichVision>(this), UWAutoLabelAxes::Function);
    }
    if (Settings && Settings->bEnableStage3)
    {
        RegisterStageRequiringAxis(NewObject<UUWStage3PartLevel>(this), UWAutoLabelAxes::Affordance);
    }

    RegisterStage(NewObject<UUWStage5BehaviorInference>(this));
    RegisterStage(NewObject<UUWStage6Validation>(this));
}
