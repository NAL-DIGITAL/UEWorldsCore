// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Harness/UWSimHarnessTypes.h"
#include "Harness/Sinks/UWJsonlSink.h"
#include "Harness/UWSimHarnessSubsystem.h"
#include "Harness/Scenarios/UWVillageScenario.h"
// The scenario now uses direct typed deps (it lives in UWSimHarness). The test
// only needs the types it asserts on: the needs attribute set and the opinion
// component, plus the ASC to read the attribute set back.
#include "UWNeedsAttributeSet.h"             // UWBio — asserted on ASC
#include "UWMemoryComponent.h"               // UWPsych — asserted on agent (M-1)
#include "UWPsychEmotionComponent.h"         // UWPsych — asserted on agent (M-1)
#include "AI/UWOpinionComponent.h"           // UWAI — asserted on agent
#include "Core/UWInteractionTags.h"          // UWTags::Affordance_* — for affordance count (M-2)
#include "AbilitySystemComponent.h"          // GAS
#include "Engine/World.h"
#include "EngineUtils.h"                     // TActorIterator — for affordance count (M-2)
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
			// No class injection needed: UWSimHarness builds agents from concrete
			// types directly, so the scenario is self-contained.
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
			// UUWNeedsAttributeSet was added via direct typed NewObject in BuildScenario.
			const UAttributeSet* NeedsSet = ASC->GetAttributeSet(UUWNeedsAttributeSet::StaticClass());
			TestNotNull("UUWNeedsAttributeSet on ASC", NeedsSet);

			// --- Opinion component present ---
			// UWTests depends on UWAI directly so we can use the typed form.
			TestNotNull("opinion component",
				A0->FindComponentByClass<UUWOpinionComponent>());

			// --- M-1: memory + emotion components present ---
			TestNotNull("memory component",
				A0->FindComponentByClass<UUWMemoryComponent>());
			TestNotNull("emotion component",
				A0->FindComponentByClass<UUWPsychEmotionComponent>());

			// --- M-2: affordance + crate actor count ---
			// Village scenario spawns: 3 Eat + 3 Rest + 2 Work affordance actors
			// and 1 flammable crate = 9 non-agent world-content actors.
			// Agents have no Actor->Tags entries; all 9 content actors carry an FName tag.
			const FName EatTag   = UWTags::Affordance_Eat.GetTag().GetTagName();
			const FName RestTag  = UWTags::Affordance_Rest.GetTag().GetTagName();
			const FName WorkTag  = UWTags::Affordance_Work.GetTag().GetTagName();
			const FName CrateTag = FName("Crate.Flammable");

			int32 ContentActorCount = 0;
			for (TActorIterator<AActor> It(W); It; ++It)
			{
				const TArray<FName>& ActorTags = (*It)->Tags;
				if (ActorTags.Contains(EatTag) || ActorTags.Contains(RestTag) ||
				    ActorTags.Contains(WorkTag) || ActorTags.Contains(CrateTag))
				{
					++ContentActorCount;
				}
			}
			TestEqual("affordance + crate count", ContentActorCount, 9);

			H->EndRun();
			W->DestroyWorld(false);
		});
	});

	Describe("StepLoop", [this]()
	{
		It("hunger rises over a run when a hunger process is active", [this]()
		{
			UWorld* W = UWorld::CreateWorld(EWorldType::Game, false);
			UUWSimHarnessSubsystem* H = W->GetSubsystem<UUWSimHarnessSubsystem>();
			if (!TestNotNull("subsystem exists", H)) { W->DestroyWorld(false); return; }

			H->SetScenario(NewObject<UUWVillageScenario>(W));

			FUWSimScenarioConfig C;
			C.AgentCount = 3;
			C.TotalHours = 4.f;
			C.StepHours = 1.f;
			H->BeginRun(C);

			// ReadNeed: resolve the agent's ASC and read the named need attribute.
			auto ReadNeed = [](AActor* A, FName Which) -> float
			{
				if (!A) { return -1.f; }
				UAbilitySystemComponent* ASC = A->FindComponentByClass<UAbilitySystemComponent>();
				if (!ASC) { return -1.f; }
				if (Which == FName("Hunger"))
				{
					return ASC->GetNumericAttribute(UUWNeedsAttributeSet::GetHungerAttribute());
				}
				if (Which == FName("Fatigue"))
				{
					return ASC->GetNumericAttribute(UUWNeedsAttributeSet::GetFatigueAttribute());
				}
				return -1.f;
			};

			const TArray<FName>& Ids = H->GetAgentIds();
			if (!TestTrue("ids non-empty", Ids.Num() > 0)) { H->EndRun(); W->DestroyWorld(false); return; }

			AActor* A = H->ResolveAgent(Ids[0]);
			if (!TestNotNull("agent resolves", A)) { H->EndRun(); W->DestroyWorld(false); return; }

			const float Before = ReadNeed(A, FName("Hunger"));
			H->RunFor();
			const float After = ReadNeed(A, FName("Hunger"));

			TestTrue("hunger increased over the run", After > Before);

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
