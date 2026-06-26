// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "UWSimulationTypes.h"
#include "UWReactionRuleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWReactionRuleSpec, "UEWorlds.Simulation.ReactionRule",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FUWReactionRuleSpec)

void FUWReactionRuleSpec::Define()
{
	Describe(TEXT("FUWReactionDef defaults"), [this]()
	{
		It(TEXT("should expose sane default gate values"), [this]()
		{
			FUWReactionDef Def;
			TestEqual(TEXT("Chance defaults to 1"), Def.Chance, 1.0f);
			TestEqual(TEXT("AppraisalCongruence defaults to 0"), Def.AppraisalCongruence, 0.0f);
			TestEqual(TEXT("AppraisalLikelihood defaults to 0"), Def.AppraisalLikelihood, 0.0f);
			TestEqual(TEXT("WitnessRadiusCm defaults to 1500"), Def.WitnessRadiusCm, 1500.0f);
			TestTrue(TEXT("MinTempC sentinel is very cold"), Def.MinTempC <= -10000.0f);
			TestTrue(TEXT("MaxTempC sentinel is very hot"), Def.MaxTempC >= 10000.0f);
		});
	});

	Describe(TEXT("FUWReactionMessage defaults"), [this]()
	{
		It(TEXT("should default to inert values"), [this]()
		{
			FUWReactionMessage Msg;
			TestFalse(TEXT("Source pointer is unset (weak)"), Msg.Source.IsValid());
			TestFalse(TEXT("Target pointer is unset (weak)"), Msg.Target.IsValid());
			TestEqual(TEXT("Location defaults to zero"), Msg.Location, FVector::ZeroVector);
			TestEqual(TEXT("Magnitude defaults to 1"), Msg.Magnitude, 1.0f);
			TestEqual(TEXT("ContextTags container starts empty"),
				Msg.ContextTags.Num(), 0);
		});
	});

	Describe(TEXT("UUWReactionRuleSubsystem::RegisterReaction"), [this]()
	{
		It(TEXT("should register a reaction with a valid trigger tag"), [this]()
		{
			// We work on a transient subsystem instance without world wiring.
			// RegisterReaction does not touch the world, so the inverted-index path
			// is the same logic that LoadReactionsFromTable would drive.
			UUWReactionRuleSubsystem* Sub = NewObject<UUWReactionRuleSubsystem>();
			TestNotNull(TEXT("Subsystem created"), Sub);

			const FGameplayTag DamageTag = FGameplayTag::RequestGameplayTag(
				FName(TEXT("UW.Event.Damage")), /*ErrorIfNotFound=*/false);
			TestTrue(TEXT("UW.Event.Damage tag valid"), DamageTag.IsValid());

			FUWReactionDef Def;
			Def.TriggerEventTag = DamageTag;
			Def.Chance = 1.0f;

			Sub->RegisterReaction(Def);

			TArray<FUWReactionDef> Found;
			Sub->GetReactionsForEvent(DamageTag, Found);
			TestEqual(TEXT("One reaction found for UW.Event.Damage"), Found.Num(), 1);
			TestEqual(TEXT("Trigger tag preserved"), Found[0].TriggerEventTag, DamageTag);
		});

		It(TEXT("should drop a registration with no trigger tag"), [this]()
		{
			UUWReactionRuleSubsystem* Sub = NewObject<UUWReactionRuleSubsystem>();

			FUWReactionDef Def; // TriggerEventTag invalid by default
			Sub->RegisterReaction(Def);

			const FGameplayTag DamageTag = FGameplayTag::RequestGameplayTag(
				FName(TEXT("UW.Event.Damage")), /*ErrorIfNotFound=*/false);

			TArray<FUWReactionDef> Found;
			Sub->GetReactionsForEvent(DamageTag, Found);
			TestEqual(TEXT("No reactions registered for unrelated tag"), Found.Num(), 0);
		});

		It(TEXT("should bucket multiple reactions on the same event tag"), [this]()
		{
			UUWReactionRuleSubsystem* Sub = NewObject<UUWReactionRuleSubsystem>();

			const FGameplayTag DeathTag = FGameplayTag::RequestGameplayTag(
				FName(TEXT("UW.Event.Death")), /*ErrorIfNotFound=*/false);

			FUWReactionDef First;
			First.TriggerEventTag = DeathTag;
			First.Chance = 0.25f;
			Sub->RegisterReaction(First);

			FUWReactionDef Second;
			Second.TriggerEventTag = DeathTag;
			Second.Chance = 0.75f;
			Sub->RegisterReaction(Second);

			TArray<FUWReactionDef> Found;
			Sub->GetReactionsForEvent(DeathTag, Found);
			TestEqual(TEXT("Two reactions registered on Death"), Found.Num(), 2);
		});

		It(TEXT("should keep different event channels isolated"), [this]()
		{
			UUWReactionRuleSubsystem* Sub = NewObject<UUWReactionRuleSubsystem>();

			const FGameplayTag DamageTag = FGameplayTag::RequestGameplayTag(
				FName(TEXT("UW.Event.Damage")), /*ErrorIfNotFound=*/false);
			const FGameplayTag DeathTag = FGameplayTag::RequestGameplayTag(
				FName(TEXT("UW.Event.Death")), /*ErrorIfNotFound=*/false);

			FUWReactionDef OnDamage;
			OnDamage.TriggerEventTag = DamageTag;
			Sub->RegisterReaction(OnDamage);

			TArray<FUWReactionDef> DamageFound;
			Sub->GetReactionsForEvent(DamageTag, DamageFound);
			TestEqual(TEXT("Damage bucket has one entry"), DamageFound.Num(), 1);

			TArray<FUWReactionDef> DeathFound;
			Sub->GetReactionsForEvent(DeathTag, DeathFound);
			TestEqual(TEXT("Death bucket is empty"), DeathFound.Num(), 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
