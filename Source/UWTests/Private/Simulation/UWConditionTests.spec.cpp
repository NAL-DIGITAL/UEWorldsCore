// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "UWConditionDef.h"
#include "UWConditionComponent.h"
#include "UWSimulationTypes.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace UWConditionTestHelpers
{
	static FGameplayTag CutTag()
	{
		return FGameplayTag::RequestGameplayTag(
			FName(TEXT("UW.Condition.Wound.Cut")), /*ErrorIfNotFound=*/false);
	}

	static FGameplayTag BurnTag()
	{
		return FGameplayTag::RequestGameplayTag(
			FName(TEXT("UW.Condition.Wound.Burn")), /*ErrorIfNotFound=*/false);
	}

	/** Build a three-stage condition def for severity-bracket coverage. */
	static UUWConditionDef* MakeStagedDef(FGameplayTag Tag, float MaxSeverity = 1.0f)
	{
		UUWConditionDef* Def = NewObject<UUWConditionDef>();
		Def->ConditionTag = Tag;
		Def->MaxSeverity = MaxSeverity;

		FUWConditionStage Mild;
		Mild.Label = TEXT("Mild");
		Mild.MinSeverity = 0.1f;
		Mild.Severity = EUWSeverityStage::Mild;
		Def->Stages.Add(Mild);

		FUWConditionStage Moderate;
		Moderate.Label = TEXT("Moderate");
		Moderate.MinSeverity = 0.5f;
		Moderate.Severity = EUWSeverityStage::Moderate;
		Def->Stages.Add(Moderate);

		FUWConditionStage Severe;
		Severe.Label = TEXT("Severe");
		Severe.MinSeverity = 0.8f;
		Severe.Severity = EUWSeverityStage::Severe;
		Def->Stages.Add(Severe);

		return Def;
	}
}

// =============================================================================
// Spec: UUWConditionDef stage-index lookup
// =============================================================================
BEGIN_DEFINE_SPEC(FUWConditionDefSpec, "UEWorlds.Simulation.ConditionDef",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FUWConditionDefSpec)

void FUWConditionDefSpec::Define()
{
	Describe(TEXT("GetStageIndexForSeverity"), [this]()
	{
		It(TEXT("should return INDEX_NONE below the first stage threshold"), [this]()
		{
			UUWConditionDef* Def = UWConditionTestHelpers::MakeStagedDef(
				UWConditionTestHelpers::CutTag());

			TestEqual(TEXT("Severity 0 returns -1"),
				Def->GetStageIndexForSeverity(0.0f), INDEX_NONE);
			TestEqual(TEXT("Severity 0.05 still below all stages"),
				Def->GetStageIndexForSeverity(0.05f), INDEX_NONE);
		});

		It(TEXT("should pick the highest stage whose threshold has been crossed"), [this]()
		{
			UUWConditionDef* Def = UWConditionTestHelpers::MakeStagedDef(
				UWConditionTestHelpers::CutTag());

			// 0.6 crosses Mild (0.1) and Moderate (0.5) — stage 1 (Moderate) wins.
			TestEqual(TEXT("Severity 0.6 maps to Moderate stage (index 1)"),
				Def->GetStageIndexForSeverity(0.6f), 1);

			// At exact threshold of Severe.
			TestEqual(TEXT("Severity 0.8 maps to Severe stage (index 2)"),
				Def->GetStageIndexForSeverity(0.8f), 2);

			// At the lowest crossable threshold.
			TestEqual(TEXT("Severity 0.1 maps to Mild stage (index 0)"),
				Def->GetStageIndexForSeverity(0.1f), 0);

			// Above the highest threshold.
			TestEqual(TEXT("Severity 1.0 still maps to Severe stage"),
				Def->GetStageIndexForSeverity(1.0f), 2);
		});

		It(TEXT("should return -1 for a def with no stages"), [this]()
		{
			UUWConditionDef* Def = NewObject<UUWConditionDef>();
			Def->ConditionTag = UWConditionTestHelpers::CutTag();

			TestEqual(TEXT("Empty stage list always returns -1"),
				Def->GetStageIndexForSeverity(0.5f), INDEX_NONE);
		});
	});
}

// =============================================================================
// Spec: UUWConditionComponent runtime state
//   AddCondition requires Authority — we spawn an actor in a transient world
//   so GetOwnerRole() returns ROLE_Authority.
// =============================================================================
BEGIN_DEFINE_SPEC(FUWConditionComponentSpec, "UEWorlds.Simulation.ConditionComponent",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	UWorld* TestWorld = nullptr;
	AActor* TestActor = nullptr;
	UUWConditionComponent* Comp = nullptr;

END_DEFINE_SPEC(FUWConditionComponentSpec)

void FUWConditionComponentSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
		check(TestWorld);

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		TestActor = TestWorld->SpawnActor<AActor>(AActor::StaticClass(),
			FVector::ZeroVector, FRotator::ZeroRotator, Params);
		check(TestActor);

		Comp = NewObject<UUWConditionComponent>(TestActor);
		Comp->RegisterComponent();
	});

	AfterEach([this]()
	{
		Comp = nullptr;
		TestActor = nullptr;
		if (TestWorld)
		{
			TestWorld->DestroyWorld(false);
			TestWorld = nullptr;
		}
	});

	Describe(TEXT("AddCondition / HasCondition"), [this]()
	{
		It(TEXT("should store an added condition"), [this]()
		{
			const FGameplayTag Cut = UWConditionTestHelpers::CutTag();
			UUWConditionDef* Def = UWConditionTestHelpers::MakeStagedDef(Cut);

			Comp->AddCondition(Def, /*InitialSeverity=*/0.2f);

			TestTrue(TEXT("HasCondition returns true after AddCondition"),
				Comp->HasCondition(Cut));

			TArray<FUWActiveCondition> Active;
			Comp->GetActiveConditions(Active);
			TestEqual(TEXT("One active condition recorded"), Active.Num(), 1);
			TestEqual(TEXT("Stored tag matches"), Active[0].ConditionTag, Cut);
			TestTrue(TEXT("Stored severity matches"),
				FMath::IsNearlyEqual(Active[0].Severity, 0.2f, 0.001f));
		});

		It(TEXT("should track two distinct conditions"), [this]()
		{
			UUWConditionDef* CutDef  = UWConditionTestHelpers::MakeStagedDef(
				UWConditionTestHelpers::CutTag());
			UUWConditionDef* BurnDef = UWConditionTestHelpers::MakeStagedDef(
				UWConditionTestHelpers::BurnTag());

			Comp->AddCondition(CutDef,  0.2f);
			Comp->AddCondition(BurnDef, 0.3f);

			TArray<FUWActiveCondition> Active;
			Comp->GetActiveConditions(Active);
			TestEqual(TEXT("Two active conditions recorded"), Active.Num(), 2);
			TestTrue(TEXT("Cut tracked"),
				Comp->HasCondition(UWConditionTestHelpers::CutTag()));
			TestTrue(TEXT("Burn tracked"),
				Comp->HasCondition(UWConditionTestHelpers::BurnTag()));
		});
	});

	Describe(TEXT("RemoveCondition"), [this]()
	{
		It(TEXT("should remove a previously-added condition"), [this]()
		{
			const FGameplayTag Cut = UWConditionTestHelpers::CutTag();
			UUWConditionDef* Def = UWConditionTestHelpers::MakeStagedDef(Cut);

			Comp->AddCondition(Def, 0.3f);
			TestTrue(TEXT("Carrying before remove"), Comp->HasCondition(Cut));

			Comp->RemoveCondition(Cut);
			TestFalse(TEXT("Not carrying after remove"), Comp->HasCondition(Cut));

			TArray<FUWActiveCondition> Active;
			Comp->GetActiveConditions(Active);
			TestEqual(TEXT("Active list is empty"), Active.Num(), 0);
		});

		It(TEXT("should leave unrelated conditions intact"), [this]()
		{
			const FGameplayTag Cut  = UWConditionTestHelpers::CutTag();
			const FGameplayTag Burn = UWConditionTestHelpers::BurnTag();
			UUWConditionDef* CutDef  = UWConditionTestHelpers::MakeStagedDef(Cut);
			UUWConditionDef* BurnDef = UWConditionTestHelpers::MakeStagedDef(Burn);

			Comp->AddCondition(CutDef, 0.2f);
			Comp->AddCondition(BurnDef, 0.3f);

			Comp->RemoveCondition(Cut);
			TestFalse(TEXT("Cut gone"), Comp->HasCondition(Cut));
			TestTrue(TEXT("Burn retained"), Comp->HasCondition(Burn));
		});
	});

	Describe(TEXT("Severity queries"), [this]()
	{
		It(TEXT("should return 0 severity for a missing condition"), [this]()
		{
			const FGameplayTag Missing = UWConditionTestHelpers::CutTag();
			TestEqual(TEXT("GetConditionSeverity returns 0 when absent"),
				Comp->GetConditionSeverity(Missing), 0.0f);
		});

		It(TEXT("should return the stored severity"), [this]()
		{
			const FGameplayTag Cut = UWConditionTestHelpers::CutTag();
			UUWConditionDef* Def = UWConditionTestHelpers::MakeStagedDef(Cut);

			Comp->AddCondition(Def, 0.42f);
			TestTrue(TEXT("Severity matches initial"),
				FMath::IsNearlyEqual(Comp->GetConditionSeverity(Cut), 0.42f, 0.001f));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
