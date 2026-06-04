#include "PBRSamplerTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "PBR/UWPBRSampler.h"
#include "PBR/UWPBRStatistics.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWPBRSamplerSyntheticTest,
    "UEWorlds.AutoLabel.PBR.SamplerSynthetic",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWPBRSamplerSyntheticTest::RunTest(const FString&)
{
    TArray<FLinearColor> Pixels;
    Pixels.Init(FLinearColor(0.9f, 0.9f, 0.9f, 1.0f), 16);
    const FUWPBRStatistics Stats =
        FUWPBRSampler::ComputeFromMetallicRoughness(Pixels, 4, 4);
    TestTrue(TEXT("metallic mean ~0.9"), FMath::IsNearlyEqual(Stats.MetallicMean, 0.9f, 0.05f));
    TestTrue(TEXT("variance near zero"), Stats.RoughnessVar < 0.01f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWPBRSamplerEmptyTest,
    "UEWorlds.AutoLabel.PBR.SamplerEmpty",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWPBRSamplerEmptyTest::RunTest(const FString&)
{
    TArray<FLinearColor> Empty;
    const FUWPBRStatistics S = FUWPBRSampler::ComputeFromMetallicRoughness(Empty, 0, 0);
    TestEqual(TEXT("zero mean"), S.MetallicMean, 0.f);
    TestEqual(TEXT("zero var"), S.RoughnessVar, 0.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWPBRSamplerVarianceTest,
    "UEWorlds.AutoLabel.PBR.SamplerVariance",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWPBRSamplerVarianceTest::RunTest(const FString&)
{
    // Two values: 0.0 and 1.0 → mean 0.5, variance 0.25.
    TArray<FLinearColor> Pixels = {
        FLinearColor(0.f, 0.f, 0.f, 0.f),
        FLinearColor(1.f, 1.f, 0.f, 0.f),
    };
    const FUWPBRStatistics S =
        FUWPBRSampler::ComputeFromMetallicRoughness(Pixels, 2, 1);
    TestTrue(TEXT("metallic mean ~0.5"), FMath::IsNearlyEqual(S.MetallicMean, 0.5f, 0.001f));
    TestTrue(TEXT("metallic variance ~0.25"), FMath::IsNearlyEqual(S.MetallicVar, 0.25f, 0.001f));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
