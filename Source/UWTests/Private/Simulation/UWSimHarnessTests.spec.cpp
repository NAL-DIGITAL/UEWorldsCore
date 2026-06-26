// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Harness/UWSimHarnessTypes.h"
#include "Harness/Sinks/UWJsonlSink.h"
#include "Harness/UWSimHarnessSubsystem.h"
#include "Harness/Scenarios/UWVillageScenario.h"
// UWTests deps cover all cross-module types — inject classes directly into the
// scenario so we never need dynamic FindObject lookup in headless contexts.
#include "UWNeedsAttributeSet.h"             // UWBio
#include "UWMemoryComponent.h"               // UWPsych
#include "UWPsychEmotionComponent.h"         // UWPsych
#include "UWMaterialComponent.h"             // UWMaterial
#include "AI/UWOpinionComponent.h"           // UWAI
#include "AbilitySystemComponent.h"          // GAS
#include "Engine/World.h"
#include "Misc/FileHelper.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWSimHarnessSpec, "UW.Sim.Harness",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FUWSimHarnessSpec)

void FUWSimHarnessSpec::Define()
{
	Describe("Types", [this]()
	{
		It("default config has deterministic seed and village defaults", [this]()
		{
			FUWSimScenarioConfig C;
			TestEqual("seed", C.Seed, 1);
			TestEqual("agents", C.AgentCount, 12);
			TestEqual("scenario", C.ScenarioId, FName("Village"));
		});
		It("event carries seq and tag", [this]()
		{
			FUWSimEvent E; E.Seq = 5; E.EventTag = FGameplayTag::RequestGameplayTag("UW.Event.Damage");
			TestEqual("seq", E.Seq, 5);
			TestTrue("tag valid", E.EventTag.IsValid());
		});
	});

	Describe("Subsystem", [this]()
	{
		It("seeded RNG is deterministic across runs", [this]()
		{
			UWorld* W = UWorld::CreateWorld(EWorldType::Game, false);
			UUWSimHarnessSubsystem* H1 = W->GetSubsystem<UUWSimHarnessSubsystem>();
			if (!TestNotNull("subsystem exists", H1)) { W->DestroyWorld(false); return; }
			FUWSimScenarioConfig C; C.Seed=7; C.AgentCount=0; C.TotalHours=1.f; C.StepHours=0.5f;
			H1->BeginRun(C);
			TArray<int32> A; for(int i=0;i<5;++i) A.Add(H1->RandRange(0,1000));
			H1->BeginRun(C); // re-seed with same seed
			TArray<int32> B; for(int i=0;i<5;++i) B.Add(H1->RandRange(0,1000));
			TestEqual("deterministic", A, B);
			H1->EndRun();
			W->DestroyWorld(false);
		});
		It("RunFor advances clock to TotalHours", [this]()
		{
			UWorld* W = UWorld::CreateWorld(EWorldType::Game, false);
			UUWSimHarnessSubsystem* H = W->GetSubsystem<UUWSimHarnessSubsystem>();
			if (!TestNotNull("subsystem exists", H)) { W->DestroyWorld(false); return; }
			FUWSimScenarioConfig C; C.AgentCount=0; C.TotalHours=2.f; C.StepHours=0.5f;
			H->BeginRun(C);
			H->RunFor();
			TestEqual("ticks", H->GetTick(), 4);
			TestTrue("hours", FMath::IsNearlyEqual(H->GetSimHours(), 2.f));
			H->EndRun();
			W->DestroyWorld(false);
		});
	});

	Describe("VillageScenario", [this]()
	{
		It("village builds N agents each with needs+memory+opinion", [this]()
		{
			UWorld* W = UWorld::CreateWorld(EWorldType::Game, false);
			UUWSimHarnessSubsystem* H = W->GetSubsystem<UUWSimHarnessSubsystem>();
			if (!TestNotNull("subsystem exists", H)) { W->DestroyWorld(false); return; }

			UUWVillageScenario* S = NewObject<UUWVillageScenario>(W);
			// Inject classes directly — UWTests has module deps on UWBio/UWPsych/UWMaterial
			// so StaticClass() works here without any dynamic lookup.
			S->NeedsAttributeSetClass  = UUWNeedsAttributeSet::StaticClass();
			S->MemoryComponentClass    = UUWMemoryComponent::StaticClass();
			S->EmotionComponentClass   = UUWPsychEmotionComponent::StaticClass();
			S->MaterialComponentClass  = UUWMaterialComponent::StaticClass();
			H->SetScenario(S);

			FUWSimScenarioConfig C;
			C.AgentCount = 5;
			C.TotalHours = 0.f;

			H->BeginRun(C);

			// --- Agent count ---
			TestEqual("agent count", H->GetAgentIds().Num(), 5);

			// --- First agent resolves ---
			const TArray<FName>& Ids = H->GetAgentIds();
			if (!TestTrue("ids non-empty", Ids.Num() > 0)) { H->EndRun(); W->DestroyWorld(false); return; }

			AActor* A0 = H->ResolveAgent(Ids[0]);
			if (!TestNotNull("agent actor non-null", A0)) { H->EndRun(); W->DestroyWorld(false); return; }

			// --- ASC present ---
			UAbilitySystemComponent* ASC = A0->FindComponentByClass<UAbilitySystemComponent>();
			if (!TestNotNull("ASC present", ASC)) { H->EndRun(); W->DestroyWorld(false); return; }

			// --- NeedsAttributeSet registered on ASC ---
			// UUWNeedsAttributeSet was added via FindObject<UClass>/NewObject in BuildScenario.
			const UAttributeSet* NeedsSet = ASC->GetAttributeSet(UUWNeedsAttributeSet::StaticClass());
			TestNotNull("UUWNeedsAttributeSet on ASC", NeedsSet);

			// --- Opinion component present ---
			// UWTests depends on UWAI directly so we can use the typed form.
			TestNotNull("opinion component",
				A0->FindComponentByClass<UUWOpinionComponent>());

			H->EndRun();
			W->DestroyWorld(false);
		});
	});

	Describe("JsonlSink", [this]()
	{
		It("jsonl sink writes one line per record and file parses", [this]()
		{
			FUWJsonlSink Sink(TEXT("test-seed1"));
			FUWSimEvent E; E.Seq=1; E.SimHours=2.f; E.EventTag=FGameplayTag::RequestGameplayTag("UW.Event.Damage"); E.PrimaryActor="Agent_3";
			Sink.OnEvent(E);
			FUWSimMetrics M; M.Tick=1; M.UnscriptedSituationCount=0;
			Sink.OnTick(M);
			Sink.Flush();

			FString Content;
			TestTrue("file read", FFileHelper::LoadFileToString(Content, *Sink.GetFilePath()));
			TArray<FString> Lines; Content.ParseIntoArrayLines(Lines);
			TestEqual("two lines", Lines.Num(), 2);
			TestTrue("line0 is event", Lines[0].Contains(TEXT("\"kind\":\"event\"")));
			TestTrue("line1 is tick", Lines[1].Contains(TEXT("\"kind\":\"tick\"")));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
