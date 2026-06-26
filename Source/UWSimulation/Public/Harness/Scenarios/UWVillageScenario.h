// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWVillageScenario — village scenario factory for the headless sim harness.
//
// BuildScenario spawns Config.AgentCount agents, each with:
//   - UAbilitySystemComponent + UUWNeedsAttributeSet (via dynamic class — UWBio
//     already depends on UWSimulation, so direct include would be circular)
//   - UUWMemoryComponent      (dynamic — UWPsych → UWSimulation cycle)
//   - UUWPsychEmotionComponent (dynamic — UWPsych → UWSimulation cycle)
//   - UUWOpinionComponent     (UWAI — direct, no cycle)
//   - UUWPersonalityComponent (UWAI — direct, no cycle)
//
// Affordance objects placed in a grid:
//   3× food   (UW.Affordance.Eat)
//   3× bed    (UW.Affordance.Rest)
//   2× work   (UW.Affordance.Work)
//   1× crate  (UUWMaterialComponent with UW.Material.Organic.Wood — combustible)
//
// Placement jitter uses Harness RNG exclusively (deterministic replay).
//
// NOTE on circular deps: UWBio, UWPsych, UWMaterial all list UWSimulation as
// a public dependency. Adding the reverse to Build.cs would create cycles.
// Those types are instantiated via FindObject<UClass>/NewObject at runtime.
// UWAI does NOT depend on UWSimulation, so UUWPersonalityComponent and
// UUWOpinionComponent are included directly (UWAI is a private dep of UWSimulation).

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Harness/UWSimInterfaces.h"
#include "UWVillageScenario.generated.h"

/**
 * Village scenario builder for the headless sim harness.
 *
 * Cognitive component classes are injected by the caller so that modules with
 * circular dependencies on UWSimulation (UWBio, UWPsych, UWMaterial) never need
 * to be listed in UWSimulation.Build.cs.  Tests call StaticClass() directly via
 * their own module deps; standalone usage relies on dynamic class lookup fallback.
 *
 * Injection pattern:
 *   UUWVillageScenario* S = NewObject<UUWVillageScenario>(Outer);
 *   S->NeedsAttributeSetClass     = UUWNeedsAttributeSet::StaticClass();
 *   S->MemoryComponentClass       = UUWMemoryComponent::StaticClass();
 *   S->EmotionComponentClass      = UUWPsychEmotionComponent::StaticClass();
 *   S->MaterialComponentClass     = UUWMaterialComponent::StaticClass();
 *   Harness->SetScenario(S);
 */
UCLASS()
class UWSIMULATION_API UUWVillageScenario : public UObject, public IUWSimScenario
{
	GENERATED_BODY()

public:
	// ── Injected class references (all optional — dynamic lookup is the fallback) ──

	/** UUWNeedsAttributeSet or subclass; set by caller to bypass dynamic lookup. */
	UPROPERTY()
	TSubclassOf<class UAttributeSet> NeedsAttributeSetClass;

	/** UUWMemoryComponent or subclass; set by caller to bypass dynamic lookup. */
	UPROPERTY()
	TSubclassOf<class UActorComponent> MemoryComponentClass;

	/** UUWPsychEmotionComponent or subclass; set by caller to bypass dynamic lookup. */
	UPROPERTY()
	TSubclassOf<class UActorComponent> EmotionComponentClass;

	/** UUWMaterialComponent or subclass; set by caller to bypass dynamic lookup. */
	UPROPERTY()
	TSubclassOf<class UActorComponent> MaterialComponentClass;

	// IUWSimScenario interface
	virtual void BuildScenario(UWorld* World, const FUWSimScenarioConfig& Config,
	                           TArray<FName>& OutAgentIds) override;

	virtual FName GetScenarioId() const override { return FName("Village"); }
};
