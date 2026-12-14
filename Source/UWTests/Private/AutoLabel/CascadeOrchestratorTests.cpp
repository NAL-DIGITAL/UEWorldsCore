// Copyright NALWorlds Team. All Rights Reserved.

#include "AutoLabel/CascadeOrchestratorTests.h"

#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Cascade/UWCascadeOrchestrator.h"
#include "Cascade/UWStageRunner.h"
#include "TagProfile/UWAxisDefinitions.h"

#if WITH_DEV_AUTOMATION_TESTS

FUWStageResult UFakeStageBumpsTaxonomy::Run(FUWTagProfile& InOutProfile, const FUWStageContext& /*Context*/)
{
    FUWAxisProfile A;
    A.Confidence = TargetConfidence;
    A.Source = TEXT("fake");
    A.Tags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Furniture.Chair"), false));
    InOutProfile.SetAxis(UWAutoLabelAxes::Taxonomy, A, GetStageId());
    FUWStageResult R; R.Status = EUWStageStatus::Updated; return R;
}

FUWStageResult UFakeStageNotCalled::Run(FUWTagProfile& /*InOutProfile*/, const FUWStageContext& /*Context*/)
{
    ++CallCount;
    FUWStageResult R; R.Status = EUWStageStatus::NoChange; return R;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelOrchestratorGateSkipsLaterStages,
    "UEWorlds.AutoLabel.Orchestrator.GateSkipsLaterStages",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelOrchestratorGateSkipsLaterStages::RunTest(const FString& Parameters)
{
    UUWCascadeOrchestrator* Orch = GEngine->GetEngineSubsystem<UUWCascadeOrchestrator>();
    TestNotNull(TEXT("Orchestrator exists"), Orch);
    if (!Orch) return false;

    UFakeStageBumpsTaxonomy* High = NewObject<UFakeStageBumpsTaxonomy>();
    UFakeStageNotCalled* Later = NewObject<UFakeStageNotCalled>();
    Orch->ResetStages();
    Orch->RegisterStage(High);
    Orch->RegisterStageRequiringAxis(Later, UWAutoLabelAxes::Taxonomy);

    FUWTagProfile Profile;
    Profile.AssetPath = TEXT("/Game/CascadeTest.Mesh");
    FUWStageContext Ctx;
    Ctx.GateThresholds = UWAutoLabelAxes::GetDefaultGateThresholds();
    Orch->RunCascade(Profile, Ctx);

    const FUWAxisProfile* Got = Profile.FindAxis(UWAutoLabelAxes::Taxonomy);
    TestNotNull(TEXT("Taxonomy axis filled"), Got);
    if (Got)
    {
        TestEqual(TEXT("Bumped to fake confidence"), Got->Confidence, 0.9f);
    }
    TestEqual(TEXT("Later stage not called (gate stopped it)"), Later->CallCount, 0);
    // Leave the shared EngineSubsystem as it was found: these tests replaced the whole
    // pipeline with fakes, and the next test to use the orchestrator is entitled to the
    // real one.
    Orch->RegisterDefaultStages();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelOrchestratorRunsAllWhenGateOpen,
    "UEWorlds.AutoLabel.Orchestrator.RunsAllWhenGateOpen",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelOrchestratorRunsAllWhenGateOpen::RunTest(const FString& Parameters)
{
    UUWCascadeOrchestrator* Orch = GEngine->GetEngineSubsystem<UUWCascadeOrchestrator>();
    if (!Orch) return false;

    UFakeStageBumpsTaxonomy* Low = NewObject<UFakeStageBumpsTaxonomy>();
    Low->TargetConfidence = 0.3f;
    UFakeStageNotCalled* Later = NewObject<UFakeStageNotCalled>();
    Orch->ResetStages();
    Orch->RegisterStage(Low);
    Orch->RegisterStageRequiringAxis(Later, UWAutoLabelAxes::Taxonomy);

    FUWTagProfile Profile;
    FUWStageContext Ctx;
    Ctx.GateThresholds = UWAutoLabelAxes::GetDefaultGateThresholds();
    Orch->RunCascade(Profile, Ctx);
    TestEqual(TEXT("Later stage called (gate open)"), Later->CallCount, 1);
    // Leave the shared EngineSubsystem as it was found: these tests replaced the whole
    // pipeline with fakes, and the next test to use the orchestrator is entitled to the
    // real one.
    Orch->RegisterDefaultStages();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
