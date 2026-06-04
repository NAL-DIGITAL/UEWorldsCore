// Copyright NALWorlds Team. All Rights Reserved.

#include "Stages/UWStage2RichVision.h"
#include "TagProfile/UWTagProfile.h"
#include "Cascade/UWStageContext.h"

FUWStageResult UUWStage2RichVision::Run(FUWTagProfile& /*InOutProfile*/, const FUWStageContext& /*Context*/)
{
    FUWStageResult Result;
    Result.Status = EUWStageStatus::Skipped;
    Result.Detail = TEXT("Stage 2 skeleton - body pending");
    return Result;
}
