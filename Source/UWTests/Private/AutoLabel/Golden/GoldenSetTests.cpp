// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Engine/Engine.h"
#include "GameplayTagContainer.h"
#include "Cascade/UWCascadeOrchestrator.h"
#include "Backend/UWVisionBackendClient.h"
#include "TagProfile/UWAxisDefinitions.h"
#include "TagProfile/UWTagProfile.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
    FString FixtureDir()
    {
        return FPaths::Combine(FPaths::ProjectPluginsDir(),
            TEXT("NAL/UEWorldsCore/Source/UWTests/Private/AutoLabel/Golden/Fixtures"));
    }

    bool LoadFixture(const FString& File, TSharedPtr<FJsonObject>& OutObj)
    {
        FString Body;
        if (!FFileHelper::LoadFileToString(Body, *File)) return false;
        const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Body);
        return FJsonSerializer::Deserialize(Reader, OutObj) && OutObj.IsValid();
    }

    bool RunFixture(FAutomationTestBase& Test, const FString& FixtureFile)
    {
        TSharedPtr<FJsonObject> Fx;
        if (!LoadFixture(FixtureFile, Fx))
        {
            Test.AddError(FString::Printf(TEXT("Failed to load fixture %s"), *FixtureFile));
            return false;
        }
        const FString AssetPath = Fx->GetStringField(TEXT("asset"));
        const TSharedPtr<FJsonObject>* ExpectedObj = nullptr;
        Fx->TryGetObjectField(TEXT("expected"), ExpectedObj);

        UUWVisionBackendClient* Client = GEngine ? GEngine->GetEngineSubsystem<UUWVisionBackendClient>() : nullptr;
        if (Client) Client->SetMockTransportForTests(TEXT(R"({"axes":{},"provenance":{"model":"phase1-stub-v1","latency_ms":1}})"));

        FUWTagProfile Profile;
        Profile.AssetPath = AssetPath;
        Profile.SchemaVersion = 1;

        FUWStageContext Ctx;
        Ctx.GateThresholds = UWAutoLabelAxes::GetDefaultGateThresholds();

        UUWCascadeOrchestrator* Orch = GEngine->GetEngineSubsystem<UUWCascadeOrchestrator>();
        if (!Orch) return false;
        Orch->RunCascade(Profile, Ctx);
        if (Client) Client->ClearMockTransportForTests();

        bool bAllOk = true;
        if (ExpectedObj && (*ExpectedObj).IsValid())
        {
            for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*ExpectedObj)->Values)
            {
                const FName Axis(*Pair.Key);
                const TArray<TSharedPtr<FJsonValue>>* Tags = nullptr;
                if (!Pair.Value->TryGetArray(Tags) || !Tags) continue;
                const FUWAxisProfile* Got = Profile.FindAxis(Axis);
                if (!Got)
                {
                    Test.AddError(FString::Printf(TEXT("Axis %s missing for %s"), *Pair.Key, *AssetPath));
                    bAllOk = false;
                    continue;
                }
                for (const TSharedPtr<FJsonValue>& Val : *Tags)
                {
                    const FString TagStr = Val->AsString();
                    const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(*TagStr), false);
                    if (!Tag.IsValid() || !Got->Tags.HasTagExact(Tag))
                    {
                        Test.AddError(FString::Printf(TEXT("Expected tag %s on axis %s for %s"),
                            *TagStr, *Pair.Key, *AssetPath));
                        bAllOk = false;
                    }
                }
            }
        }
        return bAllOk;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelGoldenChair,
    "UEWorlds.AutoLabel.Golden.Chair",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAutoLabelGoldenChair::RunTest(const FString&)
{ return RunFixture(*this, FPaths::Combine(FixtureDir(), TEXT("SM_Chair_Wooden_01.json"))); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelGoldenBarrel,
    "UEWorlds.AutoLabel.Golden.Barrel",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAutoLabelGoldenBarrel::RunTest(const FString&)
{ return RunFixture(*this, FPaths::Combine(FixtureDir(), TEXT("SM_Barrel_Wooden_01.json"))); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelGoldenLamp,
    "UEWorlds.AutoLabel.Golden.Lamp",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAutoLabelGoldenLamp::RunTest(const FString&)
{ return RunFixture(*this, FPaths::Combine(FixtureDir(), TEXT("SM_Lamp_Brass_01.json"))); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelGoldenCrate,
    "UEWorlds.AutoLabel.Golden.Crate",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAutoLabelGoldenCrate::RunTest(const FString&)
{ return RunFixture(*this, FPaths::Combine(FixtureDir(), TEXT("SM_Crate_Metal_01.json"))); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelGoldenRock,
    "UEWorlds.AutoLabel.Golden.Rock",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAutoLabelGoldenRock::RunTest(const FString&)
{ return RunFixture(*this, FPaths::Combine(FixtureDir(), TEXT("SM_Rock_Mossy_01.json"))); }

// Phase 2 golden fixtures (Task 37)
// NOTE: Function axis (UW.Taxonomy.Function.Container, .LightSource) is documented
// in the sibling YAML specs under Golden/ but not asserted here because the cascade
// only produces Function tags via Stage2 PBR (needs Material/Mesh) or a non-stub
// backend response. The JSON test driver runs the cascade with an empty mock backend
// and no UStaticMesh/AActor in FUWStageContext, so Function inference cannot fire.
// Scene_DiningRoom.yaml is also dropped from automation: the driver currently only
// supports asset-style fixtures (top-level `asset`), not scene-style (`scene`).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelGoldenBookshelf,
    "UEWorlds.AutoLabel.Golden.Bookshelf",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAutoLabelGoldenBookshelf::RunTest(const FString&)
{ return RunFixture(*this, FPaths::Combine(FixtureDir(), TEXT("SM_Bookshelf_Wood_01.json"))); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelGoldenStreetlamp,
    "UEWorlds.AutoLabel.Golden.Streetlamp",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAutoLabelGoldenStreetlamp::RunTest(const FString&)
{ return RunFixture(*this, FPaths::Combine(FixtureDir(), TEXT("SM_Streetlamp_Metal_01.json"))); }

#endif // WITH_DEV_AUTOMATION_TESTS
