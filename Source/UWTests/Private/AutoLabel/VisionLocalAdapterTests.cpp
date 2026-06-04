// Copyright NALWorlds Team. All Rights Reserved.

#include "VisionLocalAdapterTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Stages/UWVisionLocalAdapter.h"
#include "TagProfile/UWTagProfile.h"
#include "TagProfile/UWAxisDefinitions.h"
#include "GameplayTagContainer.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWVisionLocalAdapterMapsLabelTest,
    "UEWorlds.AutoLabel.Stage1.LocalAdapterMapsLabel",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWVisionLocalAdapterMapsLabelTest::RunTest(const FString&)
{
    FUWTagProfile P;
    FUWVisionLocalResult R;
    R.Label = TEXT("chair");
    R.Score = 0.91f;
    R.ModelVersion = TEXT("siglip-base");

    const bool bOk = FUWVisionLocalAdapter::ApplyToProfile(R, P);
    TestTrue(TEXT("ok"), bOk);

    const FUWAxisProfile* Tax = P.FindAxis(UWAutoLabelAxes::Taxonomy);
    TestNotNull(TEXT("taxonomy populated"), Tax);
    if (Tax)
    {
        TestTrue(TEXT("furniture chair tag"),
            Tax->Tags.HasTagExact(FGameplayTag::RequestGameplayTag(
                FName(TEXT("UW.Taxonomy.Category.Furniture.Chair")), false)));
        TestEqual(TEXT("source = siglip-local"), Tax->Source,
            FName(TEXT("siglip-local")));
        TestEqual(TEXT("confidence propagated"), Tax->Confidence, 0.91f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWVisionLocalAdapterUnknownTest,
    "UEWorlds.AutoLabel.Stage1.LocalAdapterUnknown",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWVisionLocalAdapterUnknownTest::RunTest(const FString&)
{
    FUWTagProfile P;
    FUWVisionLocalResult R;
    R.Label = TEXT("xyzzy");
    R.Score = 0.5f;

    TestFalse(TEXT("unknown label rejected"),
        FUWVisionLocalAdapter::ApplyToProfile(R, P));
    TestNull(TEXT("taxonomy axis not created"),
        P.FindAxis(UWAutoLabelAxes::Taxonomy));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
