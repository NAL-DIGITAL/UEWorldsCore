// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/EngineSubsystem.h"
#include "Cascade/UWStageRunner.h"
#include "TagProfile/UWTagProfile.h"
#include "UWCascadeOrchestrator.generated.h"

USTRUCT()
struct FUWStageEntry
{
    GENERATED_BODY()

    UPROPERTY()
    TScriptInterface<IUWStageRunner> Runner;

    /** Axes that must be NeedsAdvance for this stage to run. Empty = always run. */
    TArray<FName> GateAxes;
};

UCLASS()
class UWAUTOLABEL_API UUWCascadeOrchestrator : public UEngineSubsystem
{
    GENERATED_BODY()

public:
    /** Register a stage that always runs. */
    void RegisterStage(TScriptInterface<IUWStageRunner> Runner);

    /** Register a stage that only runs if `Axis` still needs advance. */
    void RegisterStageRequiringAxis(TScriptInterface<IUWStageRunner> Runner, FName Axis);

    /** Drop all registered stages (used by tests and re-init). */
    void ResetStages();

    /** Run all registered stages against the profile in registration order. */
    void RunCascade(FUWTagProfile& InOutProfile, FUWStageContext& Context);

    /** Returns true if a stage with the given StageId has been registered. */
    UFUNCTION(BlueprintCallable, Category="AutoLabel")
    bool IsStageRegistered(FName StageId) const;

private:
    UPROPERTY()
    TArray<FUWStageEntry> Stages;
};
