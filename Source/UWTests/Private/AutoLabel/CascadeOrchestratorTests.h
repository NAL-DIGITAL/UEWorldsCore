// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Cascade/UWStageRunner.h"
#include "TagProfile/UWTagProfile.h"
#include "CascadeOrchestratorTests.generated.h"

UCLASS()
class UFakeStageBumpsTaxonomy : public UObject, public IUWStageRunner
{
    GENERATED_BODY()
public:
    virtual FName GetStageId() const override { return TEXT("FakeBump"); }
    virtual FUWStageResult Run(FUWTagProfile& InOutProfile, const FUWStageContext& /*Context*/) override;
    float TargetConfidence = 0.9f;
};

UCLASS()
class UFakeStageNotCalled : public UObject, public IUWStageRunner
{
    GENERATED_BODY()
public:
    virtual FName GetStageId() const override { return TEXT("FakeNotCalled"); }
    virtual FUWStageResult Run(FUWTagProfile& InOutProfile, const FUWStageContext& /*Context*/) override;
    int32 CallCount = 0;
};
