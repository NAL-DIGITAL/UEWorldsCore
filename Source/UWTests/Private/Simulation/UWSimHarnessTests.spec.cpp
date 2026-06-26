// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Harness/UWSimHarnessTypes.h"
#include "Harness/Sinks/UWJsonlSink.h"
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
