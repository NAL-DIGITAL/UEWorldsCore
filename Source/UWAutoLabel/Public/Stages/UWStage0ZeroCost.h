// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Cascade/UWStageRunner.h"
#include "UWStage0ZeroCost.generated.h"

UCLASS()
class UWAUTOLABEL_API UUWStage0ZeroCost : public UObject, public IUWStageRunner
{
    GENERATED_BODY()

public:
    virtual FName GetStageId() const override { return TEXT("Stage0_ZeroCost"); }
    virtual FUWStageResult Run(FUWTagProfile& InOutProfile, const FUWStageContext& Context) override;
    virtual float GetBudgetMs() const override { return 5.f; }
};
