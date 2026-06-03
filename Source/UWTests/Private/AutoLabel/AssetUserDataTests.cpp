// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Engine/StaticMesh.h"
#include "TagProfile/UWTagProfileAssetUserData.h"
#include "TagProfile/UWAxisDefinitions.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelAssetUserDataRoundtrip,
    "UEWorlds.AutoLabel.AssetUserData.Roundtrip",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelAssetUserDataRoundtrip::RunTest(const FString& Parameters)
{
    UStaticMesh* Mesh = NewObject<UStaticMesh>();
    TestNotNull(TEXT("Created transient mesh"), Mesh);
    if (!Mesh) return false;

    FUWTagProfile Profile;
    Profile.AssetPath = TEXT("/Game/Mesh.Mesh");
    Profile.SchemaVersion = 1;
    FUWAxisProfile Axis;
    Axis.Confidence = 0.9f;
    Axis.Source = TEXT("rule");
    Axis.Tags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Furniture.Chair"), false));
    Profile.SetAxis(UWAutoLabelAxes::Taxonomy, Axis, TEXT("Stage0"));

    UUWTagProfileAssetUserData::Write(Mesh, Profile);
    FUWTagProfile Read;
    const bool bFound = UUWTagProfileAssetUserData::Read(Mesh, Read);
    TestTrue(TEXT("Profile read back"), bFound);
    TestEqual(TEXT("AssetPath preserved"), Read.AssetPath, FString(TEXT("/Game/Mesh.Mesh")));
    TestEqual(TEXT("SchemaVersion preserved"), Read.SchemaVersion, 1);
    const FUWAxisProfile* Got = Read.FindAxis(UWAutoLabelAxes::Taxonomy);
    TestNotNull(TEXT("Taxonomy axis preserved"), Got);
    if (Got)
    {
        TestEqual(TEXT("Confidence preserved"), Got->Confidence, 0.9f);
    }
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
