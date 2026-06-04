#include "PBRClassifierTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "PBR/UWPBRClassifier.h"
#include "PBR/UWPBRStatistics.h"
#include "GameplayTagContainer.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWPBRClassifyMetalTest,
    "UEWorlds.AutoLabel.PBR.ClassifyMetal",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWPBRClassifyMetalTest::RunTest(const FString&)
{
    FUWPBRStatistics S;
    S.MetallicMean = 0.85f;
    S.RoughnessMean = 0.2f;
    float Conf = 0.f;
    const FGameplayTag T = FUWPBRClassifier::ClassifyMaterial(S, Conf);
    TestTrue(TEXT("valid tag"), T.IsValid());
    TestEqual(TEXT("metal tag"), T.GetTagName(), FName(TEXT("UW.Taxonomy.Material.Metal")));
    TestTrue(TEXT("confidence > 0.6"), Conf > 0.6f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWPBRClassifyWoodTest,
    "UEWorlds.AutoLabel.PBR.ClassifyWood",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWPBRClassifyWoodTest::RunTest(const FString&)
{
    FUWPBRStatistics S;
    S.MetallicMean = 0.05f;
    S.RoughnessMean = 0.7f;
    S.AlbedoDominant = FLinearColor(0.45f, 0.30f, 0.15f);  // brown
    float Conf = 0.f;
    const FGameplayTag T = FUWPBRClassifier::ClassifyMaterial(S, Conf);
    TestEqual(TEXT("wood tag"), T.GetTagName(), FName(TEXT("UW.Taxonomy.Material.Wood")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWPBRClassifyGlassTest,
    "UEWorlds.AutoLabel.PBR.ClassifyGlass",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWPBRClassifyGlassTest::RunTest(const FString&)
{
    FUWPBRStatistics S;
    S.MetallicMean = 0.05f;
    S.RoughnessMean = 0.05f;
    float Conf = 0.f;
    const FGameplayTag T = FUWPBRClassifier::ClassifyMaterial(S, Conf);
    TestEqual(TEXT("glass tag"), T.GetTagName(), FName(TEXT("UW.Taxonomy.Material.Glass")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWPBRClassifyEmissiveTest,
    "UEWorlds.AutoLabel.PBR.ClassifyEmissive",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWPBRClassifyEmissiveTest::RunTest(const FString&)
{
    FUWPBRStatistics S;
    S.EmissiveMean = 0.8f;
    TestTrue(TEXT("is light source"), FUWPBRClassifier::IsLightSource(S));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWPBRClassifyNonEmissiveTest,
    "UEWorlds.AutoLabel.PBR.ClassifyNonEmissive",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWPBRClassifyNonEmissiveTest::RunTest(const FString&)
{
    FUWPBRStatistics S;
    S.EmissiveMean = 0.1f;
    TestFalse(TEXT("not light source"), FUWPBRClassifier::IsLightSource(S));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
