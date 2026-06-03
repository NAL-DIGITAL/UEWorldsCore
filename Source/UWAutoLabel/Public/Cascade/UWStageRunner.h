// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Cascade/UWStageStatus.h"
#include "Cascade/UWStageContext.h"
#include "TagProfile/UWTagProfile.h"
#include "UWStageRunner.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UUWStageRunner : public UInterface
{
    GENERATED_BODY()
};

class UWAUTOLABEL_API IUWStageRunner
{
    GENERATED_BODY()

public:
    /** Stable identifier of this stage (used for provenance + model_version map). */
    virtual FName GetStageId() const = 0;

    /** Run the stage. Sync stages return result directly; async stages return
     *  EUWStageStatus::Skipped immediately and post results via callbacks.
     *  Phase 1 — all stages are sync; async wrapper comes in later phases. */
    virtual FUWStageResult Run(FUWTagProfile& InOutProfile, const FUWStageContext& Context) = 0;

    /** Hard latency budget in ms — for performance tests. */
    virtual float GetBudgetMs() const { return 100.f; }
};
