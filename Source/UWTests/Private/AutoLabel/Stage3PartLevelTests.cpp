#include "Stage3PartLevelTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Stages/UWStage3PartLevel.h"
#include "TagProfile/UWTagProfile.h"
#include "Cascade/UWStageContext.h"
#include "Probes/UWAffordanceSocket.h"
#include "GameplayTagContainer.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWStage3SkeletonTest,
    "UEWorlds.AutoLabel.Stage3.Skeleton",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWStage3SkeletonTest::RunTest(const FString&)
{
    UUWStage3PartLevel* S = NewObject<UUWStage3PartLevel>();
    TestEqual(TEXT("stage id"), S->GetStageId(), FName(TEXT("Stage3_PartLevel")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWStage3MergeSocketsTest,
    "UEWorlds.AutoLabel.Stage3.MergeSockets",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWStage3MergeSocketsTest::RunTest(const FString&)
{
    FUWTagProfile P;
    TArray<FUWAffordanceSocket> Sockets;
    FUWAffordanceSocket Seat;
    Seat.Name = FName(TEXT("Seat_0"));
    Seat.Confidence = 0.8f;
    Seat.AffordanceTag = FGameplayTag::RequestGameplayTag(
        TEXT("UW.Affordance.Sittable"), false);
    Sockets.Add(Seat);
    UUWStage3PartLevel::MergeSocketsIntoProfile(P, Sockets);
    const FUWAxisProfile* Aff = P.FindAxis(FName(TEXT("Affordance")));
    TestNotNull(TEXT("affordance axis populated"), Aff);
    if (Aff)
    {
        TestTrue(TEXT("sittable tag present"),
            Aff->Tags.HasTagExact(FGameplayTag::RequestGameplayTag(
                TEXT("UW.Affordance.Sittable"), false)));
        TestEqual(TEXT("confidence ~ 0.8"), Aff->Confidence, 0.8f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWStage3NoMeshNoChangeTest,
    "UEWorlds.AutoLabel.Stage3.NoMeshNoChange",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWStage3NoMeshNoChangeTest::RunTest(const FString&)
{
    FUWTagProfile P;
    FUWStageContext Ctx;  // no mesh, no actor
    UUWStage3PartLevel* S = NewObject<UUWStage3PartLevel>();
    const FUWStageResult Result = S->Run(P, Ctx);
    TestEqual(TEXT("no change"),
        (int32)Result.Status, (int32)EUWStageStatus::NoChange);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
