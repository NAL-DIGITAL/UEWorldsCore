#include "AffordanceSocketsComponentTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/UWAffordanceSocketsComponent.h"
#include "Probes/UWAffordanceSocket.h"
#include "GameplayTagContainer.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWAffordanceSocketsAddGetTest,
    "UEWorlds.AutoLabel.Affordance.SocketsAddGet",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWAffordanceSocketsAddGetTest::RunTest(const FString&)
{
    UUWAffordanceSocketsComponent* C =
        NewObject<UUWAffordanceSocketsComponent>(GetTransientPackage());
    FUWAffordanceSocket S;
    S.Name = FName(TEXT("Seat"));
    S.LocalTransform = FTransform(FVector(0, 0, 45));
    S.Confidence = 0.9f;
    S.Source = FName(TEXT("heuristic"));
    S.AffordanceTag = FGameplayTag::RequestGameplayTag(TEXT("UW.Affordance.Sittable"), false);
    C->AddSocket(S);
    TestEqual(TEXT("count"), C->GetSocketCount(), 1);
    const FUWAffordanceSocket* Got = C->FindSocket(FName(TEXT("Seat")));
    TestNotNull(TEXT("found"), Got);
    if (Got)
    {
        TestEqual(TEXT("conf"), Got->Confidence, 0.9f);
        TestTrue(TEXT("tag valid"), Got->AffordanceTag.IsValid());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWAffordanceSocketsOverwriteByNameTest,
    "UEWorlds.AutoLabel.Affordance.SocketsOverwriteByName",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWAffordanceSocketsOverwriteByNameTest::RunTest(const FString&)
{
    UUWAffordanceSocketsComponent* C =
        NewObject<UUWAffordanceSocketsComponent>(GetTransientPackage());
    FUWAffordanceSocket A; A.Name = FName(TEXT("X")); A.Confidence = 0.5f;
    C->AddSocket(A);
    FUWAffordanceSocket B; B.Name = FName(TEXT("X")); B.Confidence = 0.8f;
    C->AddSocket(B);
    TestEqual(TEXT("still 1"), C->GetSocketCount(), 1);
    const FUWAffordanceSocket* Got = C->FindSocket(FName(TEXT("X")));
    TestNotNull(TEXT("found"), Got);
    if (Got) { TestEqual(TEXT("conf overwritten"), Got->Confidence, 0.8f); }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWAffordanceSocketsRemoveTest,
    "UEWorlds.AutoLabel.Affordance.SocketsRemove",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWAffordanceSocketsRemoveTest::RunTest(const FString&)
{
    UUWAffordanceSocketsComponent* C =
        NewObject<UUWAffordanceSocketsComponent>(GetTransientPackage());
    FUWAffordanceSocket S; S.Name = FName(TEXT("X"));
    C->AddSocket(S);
    TestTrue(TEXT("removed"), C->RemoveSocket(FName(TEXT("X"))));
    TestEqual(TEXT("empty"), C->GetSocketCount(), 0);
    TestFalse(TEXT("missing nonexistent"), C->RemoveSocket(FName(TEXT("Y"))));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
