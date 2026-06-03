// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Cascade/UWStageRunner.h"
#include "UWStage6Validation.generated.h"

UCLASS()
class UWAUTOLABEL_API UUWStage6Validation : public UObject, public IUWStageRunner
{
    GENERATED_BODY()

public:
    virtual FName GetStageId() const override { return TEXT("Stage6_Validation"); }
    virtual FUWStageResult Run(FUWTagProfile& InOutProfile, const FUWStageContext& Context) override;
    virtual float GetBudgetMs() const override { return 5.f; }

    /** Below this confidence on any axis -> bRequiresReview. */
    UPROPERTY(EditAnywhere, Category="AutoLabel")
    float ReviewThreshold = 0.4f;
};
