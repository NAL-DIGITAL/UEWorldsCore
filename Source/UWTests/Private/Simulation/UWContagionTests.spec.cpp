// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "UWSimulationTypes.h"
#include "UWContagionComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace UWContagionTestHelpers
{
	static FGameplayTag InfluenzaTag()
	{
		return FGameplayTag::RequestGameplayTag(
			FName(TEXT("UW.Contagion.Disease.Influenza")), /*ErrorIfNotFound=*/false);
	}

	static FGameplayTag PlagueTag()
	{
		return FGameplayTag::RequestGameplayTag(
			FName(TEXT("UW.Contagion.Disease.Plague")), /*ErrorIfNotFound=*/false);
	}

	static FGameplayTag RumorTag()
	{
		return FGameplayTag::RequestGameplayTag(
			FName(TEXT("UW.Contagion.Rumor")), /*ErrorIfNotFound=*/false);
	}
}

BEGIN_DEFINE_SPEC(FUWContagionSpec, "UEWorlds.Simulation.Contagion",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FUWContagionSpec)

void FUWContagionSpec::Define()
{
	Describe(TEXT("FUWContagionDef defaults"), [this]()
	{
		It(TEXT("should expose sane default propagation values"), [this]()
		{
			FUWContagionDef Def;
			TestEqual(TEXT("InitialStrength defaults to 1"), Def.InitialStrength, 1.0f);
			TestEqual(TEXT("DecayPerHour defaults to 0.05"), Def.DecayPerHour, 0.05f);
			TestEqual(TEXT("TransmissionRadiusCm defaults to 200"), Def.TransmissionRadiusCm, 200.0f);
			TestEqual(TEXT("TransmissionProbabilityPerTick defaults to 0.1"),
				Def.TransmissionProbabilityPerTick, 0.1f);
			TestEqual(TEXT("ResistanceMultiplier defaults to 0.1"), Def.ResistanceMultiplier, 0.1f);
			TestFalse(TEXT("bSpreadThroughSocial defaults to false"), Def.bSpreadThroughSocial);
		});
	});

	Describe(TEXT("UUWContagionComponent state"), [this]()
	{
		It(TEXT("should start empty"), [this]()
		{
			UUWContagionComponent* Comp = NewObject<UUWContagionComponent>();
			TestNotNull(TEXT("Component created"), Comp);

			TestEqual(TEXT("No carried payloads on construction"),
				Comp->GetCarriedPayloads().Num(), 0);
			TestFalse(TEXT("IsCarrying returns false for unseen tag"),
				Comp->IsCarrying(UWContagionTestHelpers::InfluenzaTag()));
		});

		It(TEXT("should add a payload via Infect"), [this]()
		{
			UUWContagionComponent* Comp = NewObject<UUWContagionComponent>();
			const FGameplayTag Payload = UWContagionTestHelpers::InfluenzaTag();
			const FGameplayTag Content = FGameplayTag(); // empty content is allowed

			Comp->Infect(Payload, Content, 1.0f);

			TestTrue(TEXT("IsCarrying returns true after Infect"), Comp->IsCarrying(Payload));
			TestEqual(TEXT("One payload present"), Comp->GetCarriedPayloads().Num(), 1);

			const FUWCarriedPayload& Entry = Comp->GetCarriedPayloads()[0];
			TestEqual(TEXT("Payload tag stored"), Entry.PayloadTag, Payload);
			TestEqual(TEXT("Strength stored"), Entry.Strength, 1.0f);
		});

		It(TEXT("should not add payload when strength is zero or negative"), [this]()
		{
			UUWContagionComponent* Comp = NewObject<UUWContagionComponent>();
			const FGameplayTag Payload = UWContagionTestHelpers::InfluenzaTag();

			Comp->Infect(Payload, FGameplayTag(), 0.0f);
			TestFalse(TEXT("Zero-strength infect is rejected"), Comp->IsCarrying(Payload));

			Comp->Infect(Payload, FGameplayTag(), -1.0f);
			TestFalse(TEXT("Negative-strength infect is rejected"), Comp->IsCarrying(Payload));

			TestEqual(TEXT("No payloads stored"), Comp->GetCarriedPayloads().Num(), 0);
		});

		It(TEXT("should remove payload on Cure"), [this]()
		{
			UUWContagionComponent* Comp = NewObject<UUWContagionComponent>();
			const FGameplayTag Payload = UWContagionTestHelpers::InfluenzaTag();

			Comp->Infect(Payload, FGameplayTag(), 0.8f);
			TestTrue(TEXT("Carrying before cure"), Comp->IsCarrying(Payload));

			Comp->Cure(Payload);
			TestFalse(TEXT("Not carrying after cure"), Comp->IsCarrying(Payload));
			TestEqual(TEXT("No payloads remain"), Comp->GetCarriedPayloads().Num(), 0);
		});

		It(TEXT("should track multiple distinct payloads"), [this]()
		{
			UUWContagionComponent* Comp = NewObject<UUWContagionComponent>();
			const FGameplayTag FluTag = UWContagionTestHelpers::InfluenzaTag();
			const FGameplayTag RumorTag = UWContagionTestHelpers::RumorTag();

			Comp->Infect(FluTag, FGameplayTag(), 1.0f);
			Comp->Infect(RumorTag, FGameplayTag(), 0.5f);

			TestEqual(TEXT("Two distinct payloads tracked"),
				Comp->GetCarriedPayloads().Num(), 2);
			TestTrue(TEXT("Flu carried"), Comp->IsCarrying(FluTag));
			TestTrue(TEXT("Rumor carried"), Comp->IsCarrying(RumorTag));
		});

		It(TEXT("should refresh existing payload with stronger strength"), [this]()
		{
			UUWContagionComponent* Comp = NewObject<UUWContagionComponent>();
			const FGameplayTag Payload = UWContagionTestHelpers::InfluenzaTag();

			Comp->Infect(Payload, FGameplayTag(), 0.4f);
			Comp->Infect(Payload, FGameplayTag(), 0.9f);

			TestEqual(TEXT("Still single payload entry"), Comp->GetCarriedPayloads().Num(), 1);
			TestEqual(TEXT("Strength taken as max"),
				Comp->GetCarriedPayloads()[0].Strength, 0.9f);
		});
	});

	Describe(TEXT("UUWContagionComponent::ApplyDecay"), [this]()
	{
		It(TEXT("should leave strength unchanged when hours <= 0"), [this]()
		{
			UUWContagionComponent* Comp = NewObject<UUWContagionComponent>();
			const FGameplayTag Payload = UWContagionTestHelpers::InfluenzaTag();
			Comp->Infect(Payload, FGameplayTag(), 1.0f);

			Comp->ApplyDecay(0.f);

			TestEqual(TEXT("Still carrying"), Comp->GetCarriedPayloads().Num(), 1);
			TestEqual(TEXT("Strength preserved"),
				Comp->GetCarriedPayloads()[0].Strength, 1.0f);
		});

		It(TEXT("should remove payload after enough decay hours (fallback 0.05/hr)"), [this]()
		{
			// With no UWContagionSubsystem (no world) ApplyDecay uses the 0.05/hour
			// fallback. After 25 hours strength 1.0 -> -0.25 → entry removed.
			UUWContagionComponent* Comp = NewObject<UUWContagionComponent>();
			const FGameplayTag Payload = UWContagionTestHelpers::InfluenzaTag();
			Comp->Infect(Payload, FGameplayTag(), 1.0f);

			Comp->ApplyDecay(25.0f);

			TestFalse(TEXT("Payload pruned after full decay"), Comp->IsCarrying(Payload));
			TestEqual(TEXT("List empty"), Comp->GetCarriedPayloads().Num(), 0);
		});

		It(TEXT("should reduce but retain payload when only partially decayed"), [this]()
		{
			UUWContagionComponent* Comp = NewObject<UUWContagionComponent>();
			const FGameplayTag Payload = UWContagionTestHelpers::PlagueTag();
			Comp->Infect(Payload, FGameplayTag(), 1.0f);

			// 10 hours @ 0.05/hr = 0.5 decrement. Strength becomes 0.5, payload kept.
			Comp->ApplyDecay(10.0f);

			TestTrue(TEXT("Still carrying"), Comp->IsCarrying(Payload));
			TestTrue(TEXT("Strength halved (approx 0.5)"),
				FMath::IsNearlyEqual(Comp->GetCarriedPayloads()[0].Strength, 0.5f, 0.001f));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
