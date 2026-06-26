// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Harness/UWSimHarnessTypes.h"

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
}

#endif // WITH_DEV_AUTOMATION_TESTS
