// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "UWSimulationTypes.h"
#include "UWProcessComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWProcessRuleSpec, "UEWorlds.Simulation.ProcessRule",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FUWProcessRuleSpec)

void FUWProcessRuleSpec::Define()
{
	Describe(TEXT("FUWProcessDef defaults"), [this]()
	{
		It(TEXT("should have valid defaults matching architecture spec"), [this]()
		{
			FUWProcessDef Def;
			TestEqual(TEXT("BaseRatePerHour defaults to 1"), Def.BaseRatePerHour, 1.0f);
			TestEqual(TEXT("BaseTempC defaults to 20"), Def.BaseTempC, 20.0f);
			TestEqual(TEXT("TempCoefficient defaults to 0"), Def.TempCoefficient, 0.0f);
			TestEqual(TEXT("TransitionThreshold defaults to 100"), Def.TransitionThreshold, 100.0f);
			TestFalse(TEXT("bIgnoreSignificance defaults to false"), Def.bIgnoreSignificance);
		});
	});

	Describe(TEXT("UUWProcessComponent state"), [this]()
	{
		It(TEXT("should store active process after StartProcess"), [this]()
		{
			UUWProcessComponent* Comp = NewObject<UUWProcessComponent>();
			TestNotNull(TEXT("Component created"), Comp);

			const FGameplayTag RotTag = FGameplayTag::RequestGameplayTag(
				FName(TEXT("UW.Process.Rot")), /*ErrorIfNotFound=*/false);
			TestTrue(TEXT("Rot tag is valid"), RotTag.IsValid());

			Comp->StartProcess(RotTag, 0.f);

			const TArray<FUWActiveProcess>& Active = Comp->GetActiveProcesses();
			TestEqual(TEXT("One active process"), Active.Num(), 1);
			TestEqual(TEXT("Process tag matches"), Active[0].ProcessTag, RotTag);
			TestEqual(TEXT("Initial value is zero"), Active[0].CurrentValue, 0.0f);
			TestFalse(TEXT("Has not transitioned"), Active[0].bTransitioned);
		});

		It(TEXT("should return 0 for unknown process"), [this]()
		{
			UUWProcessComponent* Comp = NewObject<UUWProcessComponent>();
			const FGameplayTag UnknownTag = FGameplayTag::RequestGameplayTag(
				FName(TEXT("UW.Process.Rot")), /*ErrorIfNotFound=*/false);

			const float Value = Comp->GetProcessValue(UnknownTag);
			TestEqual(TEXT("Value is zero for unstarted process"), Value, 0.0f);
		});

		It(TEXT("should increment CurrentValue when ApplyDelta is called"), [this]()
		{
			UUWProcessComponent* Comp = NewObject<UUWProcessComponent>();
			const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(
				FName(TEXT("UW.Process.Rot")), /*ErrorIfNotFound=*/false);

			Comp->StartProcess(Tag, 0.f);
			Comp->ApplyDelta(Tag, 10.0f, 1.0f);

			TestEqual(TEXT("Value incremented by delta"), Comp->GetProcessValue(Tag), 10.0f);

			const TArray<FUWActiveProcess>& Active = Comp->GetActiveProcesses();
			TestEqual(TEXT("Accumulated hours updated"), Active[0].AccumulatedHours, 1.0f);

			// Second delta accumulates
			Comp->ApplyDelta(Tag, 5.5f, 0.5f);
			TestTrue(TEXT("Value accumulated to 15.5"),
				FMath::IsNearlyEqual(Comp->GetProcessValue(Tag), 15.5f, 0.001f));
		});

		It(TEXT("should remove process from active list when stopped"), [this]()
		{
			UUWProcessComponent* Comp = NewObject<UUWProcessComponent>();
			const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(
				FName(TEXT("UW.Process.Rot")), /*ErrorIfNotFound=*/false);

			Comp->StartProcess(Tag, 50.f);
			TestEqual(TEXT("One process active before stop"), Comp->GetActiveProcesses().Num(), 1);

			Comp->StopProcess(Tag);
			TestEqual(TEXT("Zero processes active after stop"), Comp->GetActiveProcesses().Num(), 0);
			TestEqual(TEXT("Value is zero after stop"), Comp->GetProcessValue(Tag), 0.0f);
		});

		It(TEXT("should reset existing process when StartProcess is called twice"), [this]()
		{
			UUWProcessComponent* Comp = NewObject<UUWProcessComponent>();
			const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(
				FName(TEXT("UW.Process.Rot")), /*ErrorIfNotFound=*/false);

			Comp->StartProcess(Tag, 0.f);
			Comp->ApplyDelta(Tag, 42.f, 5.0f);
			TestEqual(TEXT("Value advanced"), Comp->GetProcessValue(Tag), 42.0f);

			// Re-start with new initial value resets accumulated state.
			Comp->StartProcess(Tag, 7.f);

			TestEqual(TEXT("Still one active process"), Comp->GetActiveProcesses().Num(), 1);
			TestEqual(TEXT("Value reset to new initial"), Comp->GetProcessValue(Tag), 7.0f);
			TestEqual(TEXT("Hours reset to zero"), Comp->GetActiveProcesses()[0].AccumulatedHours, 0.0f);
		});

		It(TEXT("should ignore invalid tags in StartProcess"), [this]()
		{
			UUWProcessComponent* Comp = NewObject<UUWProcessComponent>();
			Comp->StartProcess(FGameplayTag(), 10.f);
			TestEqual(TEXT("No process added for invalid tag"), Comp->GetActiveProcesses().Num(), 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
