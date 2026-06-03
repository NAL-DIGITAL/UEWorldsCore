// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Cascade/UWStageRunner.h"
#include "UWStage1WholeMeshVision.generated.h"

UCLASS()
class UWAUTOLABEL_API UUWStage1WholeMeshVision : public UObject, public IUWStageRunner
{
    GENERATED_BODY()

public:
    virtual FName GetStageId() const override { return TEXT("Stage1_WholeMeshVision"); }
    virtual FUWStageResult Run(FUWTagProfile& InOutProfile, const FUWStageContext& Context) override;
    virtual float GetBudgetMs() const override { return 1000.f; }

    /** Override in test code; otherwise built from Settings.bPreferLocalCLIP. */
    bool bForceRemote = false;
};
