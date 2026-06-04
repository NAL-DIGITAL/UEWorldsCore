// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Cascade/UWStageRunner.h"
#include "UWStage2RichVision.generated.h"

UCLASS()
class UWAUTOLABEL_API UUWStage2RichVision : public UObject, public IUWStageRunner
{
    GENERATED_BODY()

public:
    virtual FName GetStageId() const override { return TEXT("Stage2_RichVision"); }
    virtual FUWStageResult Run(FUWTagProfile& InOutProfile, const FUWStageContext& Context) override;
    virtual float GetBudgetMs() const override { return 3000.f; }

    /** Convert PBR stats into a Material tag and write onto the profile.
     *  Also lights up Function.LightSource if emissive intensity is high. */
    static void ApplyPBRStatsToProfile(FUWTagProfile& InOut,
        const struct FUWPBRStatistics& Stats);
};
