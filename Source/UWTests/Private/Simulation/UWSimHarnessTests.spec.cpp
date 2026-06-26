// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Harness/UWSimHarnessTypes.h"
#include "Harness/Sinks/UWJsonlSink.h"
#include "Harness/UWSimHarnessSubsystem.h"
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
