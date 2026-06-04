// Copyright NALWorlds Team. All Rights Reserved.

#include "UWAutoLabelConsole.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "EngineUtils.h"
#include "Cascade/UWCascadeOrchestrator.h"
#include "Scene/UWSceneAnalyzer.h"
#include "TagProfile/UWAxisDefinitions.h"
#include "TagProfile/UWTagProfileStore.h"
#include "UWAutoLabel.h"
#include "UWAutoLabelSettings.h"

namespace
{
    static UWorld* FindRunningWorld()
    {
        if (!GEngine) return nullptr;
        for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
        {
            if (Ctx.World() && (Ctx.WorldType == EWorldType::PIE || Ctx.WorldType == EWorldType::Game || Ctx.WorldType == EWorldType::Editor))
            {
                return Ctx.World();
            }
        }
        return nullptr;
    }

    static FUWStageContext MakeContext(UWorld* World)
    {
        FUWStageContext Ctx;
        Ctx.World = World;
        const UUWAutoLabelSettings* Settings = GetDefault<UUWAutoLabelSettings>();
        Ctx.GateThresholds = UWAutoLabelAxes::GetDefaultGateThresholds();
        if (Settings)
        {
            for (const TPair<FName, float>& Pair : Settings->GateThresholdOverrides)
            {
                Ctx.GateThresholds.Add(Pair.Key, Pair.Value);
            }
        }
        return Ctx;
    }

    static void TagAsset(const TArray<FString>& Args, UWorld*)
    {
        if (Args.Num() == 0)
        {
            UE_LOG(LogUWAutoLabel, Warning, TEXT("Usage: uw.AutoTag.Asset <meshAssetPath>"));
            return;
        }
        UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Args[0]);
        if (!Mesh)
        {
            UE_LOG(LogUWAutoLabel, Warning, TEXT("Mesh not found: %s"), *Args[0]);
            return;
        }
        UUWCascadeOrchestrator* Orch = GEngine->GetEngineSubsystem<UUWCascadeOrchestrator>();
        UUWTagProfileStore* Store = GEngine->GetEngineSubsystem<UUWTagProfileStore>();
        if (!Orch || !Store) return;

        FUWTagProfile Profile;
        Store->GetForMesh(Mesh, Profile);
        Profile.AssetPath = Mesh->GetPathName();
        Profile.SchemaVersion = GetDefault<UUWAutoLabelSettings>()->SchemaVersion;

        FUWStageContext Ctx = MakeContext(FindRunningWorld());
        Ctx.Mesh = Mesh;
        Orch->RunCascade(Profile, Ctx);
        Store->PutForMesh(Mesh, Profile);

        UE_LOG(LogUWAutoLabel, Log, TEXT("Tagged %s -> %d axes, review=%s"),
            *Mesh->GetPathName(), Profile.Axes.Num(),
            Profile.bRequiresReview ? TEXT("true") : TEXT("false"));
    }

    static void TagLevel(const TArray<FString>&, UWorld* World)
    {
        UWorld* Use = World ? World : FindRunningWorld();
        if (!Use)
        {
            UE_LOG(LogUWAutoLabel, Warning, TEXT("No world available"));
            return;
        }
        UUWCascadeOrchestrator* Orch = GEngine->GetEngineSubsystem<UUWCascadeOrchestrator>();
        UUWTagProfileStore* Store = GEngine->GetEngineSubsystem<UUWTagProfileStore>();
        if (!Orch || !Store) return;

        int32 ProcessedMeshes = 0;
        TSet<UStaticMesh*> Done;
        for (TActorIterator<AStaticMeshActor> It(Use); It; ++It)
        {
            AStaticMeshActor* Actor = *It;
            UStaticMesh* Mesh = Actor->GetStaticMeshComponent() ? Actor->GetStaticMeshComponent()->GetStaticMesh() : nullptr;
            if (!Mesh || Done.Contains(Mesh)) continue;
            Done.Add(Mesh);

            FUWTagProfile Profile;
            Store->GetForMesh(Mesh, Profile);
            Profile.AssetPath = Mesh->GetPathName();
            Profile.SchemaVersion = GetDefault<UUWAutoLabelSettings>()->SchemaVersion;

            FUWStageContext Ctx = MakeContext(Use);
            Ctx.Mesh = Mesh;
            Ctx.Actor = Actor;
            Orch->RunCascade(Profile, Ctx);
            Store->PutForMesh(Mesh, Profile);
            ++ProcessedMeshes;
        }
        UE_LOG(LogUWAutoLabel, Log, TEXT("Tagged %d unique meshes in level"), ProcessedMeshes);
    }

    static void TagScene(const TArray<FString>&, UWorld* World)
    {
        UWorld* Use = World ? World : FindRunningWorld();
        if (!Use)
        {
            UE_LOG(LogUWAutoLabel, Warning, TEXT("[uw.AutoTag.Scene] no world"));
            return;
        }
        UUWSceneAnalyzer* Analyzer = Use->GetSubsystem<UUWSceneAnalyzer>();
        if (!Analyzer)
        {
            UE_LOG(LogUWAutoLabel, Warning, TEXT("[uw.AutoTag.Scene] no analyzer subsystem"));
            return;
        }
        TArray<FVector> Pts;
        for (TActorIterator<AActor> It(Use); It; ++It)
        {
            Pts.Add(It->GetActorLocation());
        }
        FUWSceneTags Out;
        Analyzer->AnalyzeActorPositions(Pts, /*EpsCm=*/500.f, /*MinPts=*/3, Out);
        UE_LOG(LogUWAutoLabel, Log, TEXT("[uw.AutoTag.Scene] %d region(s)"),
            Out.SpatialRegions.Num());
    }
}

namespace UWAutoLabelConsole
{
    void Register(TArray<IConsoleObject*>& OutHandles)
    {
        OutHandles.Add(IConsoleManager::Get().RegisterConsoleCommand(
            TEXT("uw.AutoTag.Asset"),
            TEXT("Run cascade on a single mesh: uw.AutoTag.Asset /Game/.../SM_X.SM_X"),
            FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TagAsset),
            ECVF_Default));
        OutHandles.Add(IConsoleManager::Get().RegisterConsoleCommand(
            TEXT("uw.AutoTag.Level"),
            TEXT("Run cascade on every unique StaticMesh in the current level"),
            FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TagLevel),
            ECVF_Default));
        OutHandles.Add(IConsoleManager::Get().RegisterConsoleCommand(
            TEXT("uw.AutoTag.Scene"),
            TEXT("Run scene-level auto-tagging on the current world (DBSCAN regions + tags)."),
            FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TagScene),
            ECVF_Default));
    }

    void Unregister(TArray<IConsoleObject*>& InHandles)
    {
        for (IConsoleObject* Obj : InHandles)
        {
            if (Obj) { IConsoleManager::Get().UnregisterConsoleObject(Obj); }
        }
        InHandles.Reset();
    }
}
