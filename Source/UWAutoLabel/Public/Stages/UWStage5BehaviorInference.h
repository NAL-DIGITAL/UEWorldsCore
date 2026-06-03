// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Cascade/UWStageRunner.h"
#include "UWStage5BehaviorInference.generated.h"

UCLASS()
class UWAUTOLABEL_API UUWStage5BehaviorInference : public UObject, public IUWStageRunner
{
    GENERATED_BODY()

public:
    virtual FName GetStageId() const override { return TEXT("Stage5_BehaviorInference"); }
    virtual FUWStageResult Run(FUWTagProfile& InOutProfile, const FUWStageContext& Context) override;
    virtual float GetBudgetMs() const override { return 10.f; }
};
