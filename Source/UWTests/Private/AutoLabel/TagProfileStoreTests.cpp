// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "TagProfile/UWTagProfileStore.h"
#include "TagProfile/UWAxisDefinitions.h"

#if WITH_DEV_AUTOMATION_TESTS

static FUWTagProfile MakeProfile(const FString& Path, float Conf)
{
    FUWTagProfile P;
    P.AssetPath = Path;
    P.SchemaVersion = 1;
    FUWAxisProfile A;
    A.Confidence = Conf;
    A.Source = TEXT("rule");
    A.Tags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Furniture.Chair"), false));
    P.SetAxis(UWAutoLabelAxes::Taxonomy, A, TEXT("Stage0"));
    return P;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelStoreInMemoryHit,
    "UEWorlds.AutoLabel.Store.InMemoryHit",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelStoreInMemoryHit::RunTest(const FString& Parameters)
{
    UUWTagProfileStore* Store = GEngine->GetEngineSubsystem<UUWTagProfileStore>();
    TestNotNull(TEXT("Store subsystem exists"), Store);
    if (!Store) return false;

    const FString Path = TEXT("/Game/UnitTestStoreInMemory.Mesh");
    Store->Clear(Path);
    Store->Put(Path, MakeProfile(Path, 0.5f));
    FUWTagProfile Got;
    TestTrue(TEXT("Profile found in memory"), Store->Get(Path, Got));
    TestEqual(TEXT("AssetPath preserved"), Got.AssetPath, Path);
    Store->Clear(Path);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelStoreClearRemoves,
    "UEWorlds.AutoLabel.Store.ClearRemoves",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelStoreClearRemoves::RunTest(const FString& Parameters)
{
    UUWTagProfileStore* Store = GEngine->GetEngineSubsystem<UUWTagProfileStore>();
    if (!Store) return false;
    const FString Path = TEXT("/Game/UnitTestStoreClear.Mesh");
    Store->Put(Path, MakeProfile(Path, 0.5f));
    Store->Clear(Path);
    FUWTagProfile Got;
    TestFalse(TEXT("Profile not found after clear"), Store->Get(Path, Got));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelStoreReadsAssetUserData,
    "UEWorlds.AutoLabel.Store.ReadsAssetUserData",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelStoreReadsAssetUserData::RunTest(const FString& Parameters)
{
    UUWTagProfileStore* Store = GEngine->GetEngineSubsystem<UUWTagProfileStore>();
    if (!Store) return false;

    UStaticMesh* Mesh = NewObject<UStaticMesh>();
    const FString Path = Mesh->GetPathName();
    FUWTagProfile Stamped = MakeProfile(Path, 0.7f);
    UUWTagProfileAssetUserData::Write(Mesh, Stamped);

    Store->Clear(Path);
    FUWTagProfile Loaded;
    const bool bGot = Store->GetForMesh(Mesh, Loaded);
    TestTrue(TEXT("Profile lifted from AssetUserData"), bGot);
    if (bGot)
    {
        TestEqual(TEXT("AssetPath matches"), Loaded.AssetPath, Path);
    }
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
