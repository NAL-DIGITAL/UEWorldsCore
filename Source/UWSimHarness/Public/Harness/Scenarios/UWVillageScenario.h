// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWVillageScenario — village scenario factory for the headless sim harness.
//
// BuildScenario spawns Config.AgentCount agents, each with:
//   - UAbilitySystemComponent + UUWNeedsAttributeSet (UWBio)
//   - UUWMemoryComponent       (UWPsych)
//   - UUWPsychEmotionComponent (UWPsych)
//   - UUWOpinionComponent      (UWAI)
//   - UUWPersonalityComponent  (UWAI)
//
// Affordance objects placed in a grid:
//   3× food   (UW.Affordance.Eat)
//   3× bed    (UW.Affordance.Rest)
//   2× work   (UW.Affordance.Work)
//   1× crate  (UUWMaterialComponent with UW.Material.Organic.Wood — combustible)
//
// Placement jitter uses Harness RNG exclusively (deterministic replay).
//
// Direct typed dependencies: this scenario lives in the top-level UWSimHarness
// module, which depends on UWBio/UWPsych/UWAI/UWMaterial. Those modules depend on
// UWSimulation (not on UWSimHarness), so there is NO dependency cycle and every
// cognitive component is constructed via its concrete C++ type — no reflection,
// no class injection, no dynamic FindObject lookup.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Harness/UWSimInterfaces.h"
#include "UWVillageScenario.generated.h"

/**
 * Village scenario builder for the headless sim harness.
 *
 * Usage:
 *   UUWVillageScenario* S = NewObject<UUWVillageScenario>(Outer);
 *   Harness->SetScenario(S);
 *   Harness->BeginRun(Config);
 */
UCLASS()
class UWSIMHARNESS_API UUWVillageScenario : public UObject, public IUWSimScenario
{
	GENERATED_BODY()

public:
	// IUWSimScenario interface
	virtual void BuildScenario(UWorld* World, const FUWSimScenarioConfig& Config,
	                           TArray<FName>& OutAgentIds) override;

	virtual FName GetScenarioId() const override { return FName("Village"); }
};
