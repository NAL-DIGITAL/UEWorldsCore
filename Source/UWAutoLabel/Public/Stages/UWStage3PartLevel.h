// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Cascade/UWStageRunner.h"
#include "Probes/UWAffordanceSocket.h"
#include "UWStage3PartLevel.generated.h"

UCLASS()
class UWAUTOLABEL_API UUWStage3PartLevel : public UObject, public IUWStageRunner
{
    GENERATED_BODY()
public:
    virtual FName GetStageId() const override { return FName(TEXT("Stage3_PartLevel")); }
    virtual float GetBudgetMs() const override { return 5000.f; }
    virtual FUWStageResult Run(FUWTagProfile& InOutProfile, const FUWStageContext& Context) override;

    /** Merge probe-generated sockets into the profile's Affordance axis. Public for testing. */
    static void MergeSocketsIntoProfile(FUWTagProfile& InOut,
        const TArray<FUWAffordanceSocket>& Sockets);
};
