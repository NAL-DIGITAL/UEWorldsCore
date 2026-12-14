// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "../Helpers/UWTestHelpers.h"
#include "UWMaterialDef.h"
#include "UWMaterialComponent.h"
#include "UWMaterialRegistry.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace UWMaterialTestHelpers
{
	static FGameplayTag SteelTag()
	{
		return FGameplayTag::RequestGameplayTag(
			FName(TEXT("UW.Material.Metal.Steel")), /*ErrorIfNotFound=*/false);
	}

	static FGameplayTag WoodTag()
	{
		return FGameplayTag::RequestGameplayTag(
			FName(TEXT("UW.Material.Organic.Wood")), /*ErrorIfNotFound=*/false);
	}

	static UUWMaterialDef* MakeMaterial(FGameplayTag Tag)
	{
		UUWMaterialDef* Def = NewObject<UUWMaterialDef>();
		Def->MaterialTag = Tag;
		return Def;
	}
}

BEGIN_DEFINE_SPEC(FUWMaterialSpec, "UEWorlds.Simulation.Material",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FUWMaterialSpec)

void FUWMaterialSpec::Define()
{
	Describe(TEXT("UUWMaterialDef defaults"), [this]()
	{
		It(TEXT("should match the architecture spec for physical defaults"), [this]()
		{
			UUWMaterialDef* Def = NewObject<UUWMaterialDef>();
			TestNotNull(TEXT("Asset created"), Def);

			TestEqual(TEXT("DensityKgM3 default"),        Def->DensityKgM3,        1000.0f);
			TestEqual(TEXT("SpecificHeatSolid default"),  Def->SpecificHeatSolid,  4186.0f);
			TestEqual(TEXT("SpecificHeatLiquid default"), Def->SpecificHeatLiquid, 4186.0f);
			TestEqual(TEXT("MeltPointC default"),         Def->MeltPointC,         100.0f);
			TestEqual(TEXT("FreezePointC default"),       Def->FreezePointC,       0.0f);
			TestEqual(TEXT("IgnitionPointC default"),     Def->IgnitionPointC,     9999.0f);
			TestEqual(TEXT("MaxOperatingTempC default"),  Def->MaxOperatingTempC,  9999.0f);
			TestEqual(TEXT("ThermalConductivity default"), Def->ThermalConductivity, 0.1f);
			TestEqual(TEXT("Hardness default"),           Def->Hardness,           1.0f);
			TestFalse(TEXT("bCombustible defaults to false"), Def->bCombustible);
			TestFalse(TEXT("bSoft defaults to false"), Def->bSoft);
			TestFalse(TEXT("bRotting defaults to false"), Def->bRotting);
			TestFalse(TEXT("bElectricalConductor defaults to false"), Def->bElectricalConductor);
		});

		It(TEXT("should expose a zero-initialised resistance vector"), [this]()
		{
			UUWMaterialDef* Def = NewObject<UUWMaterialDef>();
			TestEqual(TEXT("Bash resistance default"),   Def->Resistances.Bash,   0.0f);
			TestEqual(TEXT("Cut resistance default"),    Def->Resistances.Cut,    0.0f);
			TestEqual(TEXT("Acid resistance default"),   Def->Resistances.Acid,   0.0f);
			TestEqual(TEXT("Heat resistance default"),   Def->Resistances.Heat,   0.0f);
			TestEqual(TEXT("Bullet resistance default"), Def->Resistances.Bullet, 0.0f);
		});
	});

	Describe(TEXT("UUWMaterialComponent state"), [this]()
	{
		It(TEXT("should start with an unset material tag"), [this]()
		{
			UUWMaterialComponent* Comp = NewObject<UUWMaterialComponent>();
			TestNotNull(TEXT("Component created"), Comp);
			TestFalse(TEXT("MaterialTag is initially invalid"), Comp->MaterialTag.IsValid());
		});

		It(TEXT("should update its tag via SetMaterial"), [this]()
		{
			UUWMaterialComponent* Comp = NewObject<UUWMaterialComponent>();
			const FGameplayTag Steel = UWMaterialTestHelpers::SteelTag();
			TestTrue(TEXT("Steel tag is valid"), Steel.IsValid());

			Comp->SetMaterial(Steel);
			TestEqual(TEXT("MaterialTag matches Steel"), Comp->MaterialTag, Steel);
		});

		It(TEXT("should mutate the tag on each SetMaterial call"), [this]()
		{
			// FUWOnMaterialChanged is a DYNAMIC multicast delegate (UFUNCTION-based)
			// so non-UObject lambdas cannot bind. Verify the observable side effect
			// — the replicated MaterialTag — across two transitions.
			UUWMaterialComponent* Comp = NewObject<UUWMaterialComponent>();
			const FGameplayTag Steel = UWMaterialTestHelpers::SteelTag();
			const FGameplayTag Wood  = UWMaterialTestHelpers::WoodTag();

			Comp->SetMaterial(Steel);
			TestEqual(TEXT("After first set, tag is Steel"), Comp->MaterialTag, Steel);

			Comp->SetMaterial(Wood);
			TestEqual(TEXT("After second set, tag is Wood"), Comp->MaterialTag, Wood);
		});
	});

	Describe(TEXT("UUWMaterialRegistry"), [this]()
	{
		It(TEXT("should register and resolve by tag"), [this]()
		{
			// A UGameInstanceSubsystem declares ClassWithin = UGameInstance, so the transient
			// package is an invalid outer and NewObject() ensures on it.
			UUWMaterialRegistry* Registry = NewObject<UUWMaterialRegistry>(UWTest::NewTestGameInstance());
			TestNotNull(TEXT("Registry created"), Registry);
			TestEqual(TEXT("Registry starts empty"), Registry->GetRegisteredCount(), 0);

			const FGameplayTag Steel = UWMaterialTestHelpers::SteelTag();
			UUWMaterialDef* Def = UWMaterialTestHelpers::MakeMaterial(Steel);

			Registry->RegisterMaterial(Def);
			TestEqual(TEXT("One material registered"), Registry->GetRegisteredCount(), 1);

			UUWMaterialDef* Resolved = Registry->FindMaterial(Steel);
			TestNotNull(TEXT("Steel resolves to a def"), Resolved);
			TestEqual(TEXT("Resolved def is the registered instance"), Resolved, Def);
		});

		It(TEXT("should ignore null defs and unregistered tags"), [this]()
		{
			// A UGameInstanceSubsystem declares ClassWithin = UGameInstance, so the transient
			// package is an invalid outer and NewObject() ensures on it.
			UUWMaterialRegistry* Registry = NewObject<UUWMaterialRegistry>(UWTest::NewTestGameInstance());
			Registry->RegisterMaterial(nullptr);
			TestEqual(TEXT("Null def is ignored"), Registry->GetRegisteredCount(), 0);

			UUWMaterialDef* Empty = NewObject<UUWMaterialDef>(); // no MaterialTag set
			Registry->RegisterMaterial(Empty);
			TestEqual(TEXT("Empty-tag def is ignored"), Registry->GetRegisteredCount(), 0);

			UUWMaterialDef* Found = Registry->FindMaterial(UWMaterialTestHelpers::WoodTag());
			TestNull(TEXT("Lookup for unregistered tag returns null"), Found);
		});

		It(TEXT("should overwrite a previous mapping for the same tag"), [this]()
		{
			// A UGameInstanceSubsystem declares ClassWithin = UGameInstance, so the transient
			// package is an invalid outer and NewObject() ensures on it.
			UUWMaterialRegistry* Registry = NewObject<UUWMaterialRegistry>(UWTest::NewTestGameInstance());
			const FGameplayTag Steel = UWMaterialTestHelpers::SteelTag();

			UUWMaterialDef* First  = UWMaterialTestHelpers::MakeMaterial(Steel);
			UUWMaterialDef* Second = UWMaterialTestHelpers::MakeMaterial(Steel);

			Registry->RegisterMaterial(First);
			Registry->RegisterMaterial(Second);

			TestEqual(TEXT("Single entry retained"), Registry->GetRegisteredCount(), 1);
			TestEqual(TEXT("Latest def wins"), Registry->FindMaterial(Steel), Second);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
