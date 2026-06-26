// Copyright NALWorlds Team. All Rights Reserved.

#include "Harness/Scenarios/UWVillageScenario.h"
#include "Harness/UWSimHarnessSubsystem.h"
#include "UWSimHarnessModule.h"        // LogUWSimHarness
#include "Core/UWInteractionTags.h"    // Affordance_Eat/Rest/Work
#include "Core/UWSimulationTags.h"     // Material_Organic_Wood

// Cognitive substrate components — included directly. UWSimHarness depends on all
// of these modules; they depend on UWSimulation (not on UWSimHarness), so there is
// no dependency cycle and no need for any reflection / dynamic class lookup.
#include "UWNeedsAttributeSet.h"           // UWBio
#include "UWMemoryComponent.h"             // UWPsych
#include "UWPsychEmotionComponent.h"       // UWPsych
#include "AI/UWOpinionComponent.h"         // UWAI
#include "AI/UWPersonalityComponent.h"     // UWAI
#include "UWMaterialComponent.h"           // UWMaterial
#include "UWMaterialDef.h"                 // UWMaterial — combustion fields for the wood def
#include "UWThermalMaterialComponent.h"    // UWMaterial — crate thermal bridge
#include "UWContagionComponent.h"          // UWSimulation — seeded contagion carrier
#include "UWContagionSubsystem.h"          // UWSimulation — IgniteContagion / SeedDeterministic
#include "UWProcessComponent.h"            // UWSimulation — value-over-time needs
#include "ThermoForgeSourceComponent.h"    // ThermoForge — deterministic heat source

// GAS
#include "AbilitySystemComponent.h"

// UE
#include "Engine/World.h"
#include "GameFramework/Actor.h"

// ---------------------------------------------------------------------------
// Internal helpers
// ---------------------------------------------------------------------------

namespace UWVillageScenarioLocal
{
	/**
	 * Spawn a plain affordance marker actor and stamp it with an FName tag
	 * so the harness and any scenario inspector can identify it.
	 */
	static AActor* SpawnAffordanceActor(UWorld* World, UUWSimHarnessSubsystem* Harness,
	                                    FName AffordanceTagName)
	{
		const float X = static_cast<float>(Harness->RandRange(1500, 4000));
		const float Y = static_cast<float>(Harness->RandRange(-2000, 2000));

		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* A = World->SpawnActor<AActor>(AActor::StaticClass(),
		                                     FVector(X, Y, 0.f),
		                                     FRotator::ZeroRotator, P);
		if (A)
		{
			A->Tags.Add(AffordanceTagName);
		}
		return A;
	}

	/** NewObject + register an ActorComponent of concrete type T on Actor. */
	template <typename T>
	static T* AddComponent(AActor* Actor)
	{
		T* Comp = NewObject<T>(Actor, T::StaticClass());
		Actor->AddInstanceComponent(Comp);
		Comp->RegisterComponent();
		return Comp;
	}
}

// ---------------------------------------------------------------------------
// IUWSimScenario implementation
// ---------------------------------------------------------------------------

void UUWVillageScenario::BuildScenario(UWorld* World,
                                       const FUWSimScenarioConfig& Config,
                                       TArray<FName>& OutAgentIds)
{
	UUWSimHarnessSubsystem* Harness = World->GetSubsystem<UUWSimHarnessSubsystem>();
	if (!Harness)
	{
		UE_LOG(LogUWSimHarness, Error, TEXT("UWVillageScenario: no UUWSimHarnessSubsystem found"));
		return;
	}

	// =========================================================================
	// Spawn agents
	// =========================================================================
	for (int32 i = 0; i < Config.AgentCount; ++i)
	{
		// Deterministic placement via harness RNG — never FMath::Rand
		const float X = static_cast<float>(Harness->RandRange(-1000, 1000));
		const float Y = static_cast<float>(Harness->RandRange(-1000, 1000));

		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		AActor* Agent = World->SpawnActor<AActor>(AActor::StaticClass(),
		                                          FVector(X, Y, 0.f),
		                                          FRotator::ZeroRotator,
		                                          SpawnParams);
		if (!Agent)
		{
			UE_LOG(LogUWSimHarness, Warning, TEXT("UWVillageScenario: failed to spawn agent %d"), i);
			continue;
		}

		// ── 1. UAbilitySystemComponent ────────────────────────────────────────
		UAbilitySystemComponent* ASC =
			UWVillageScenarioLocal::AddComponent<UAbilitySystemComponent>(Agent);

		// ── 2. UUWNeedsAttributeSet (UWBio) ─────────────────────────────────────
		// Direct typed construction; must be added BEFORE InitAbilityActorInfo.
		UUWNeedsAttributeSet* NeedsSet = NewObject<UUWNeedsAttributeSet>(Agent);
		ASC->AddAttributeSetSubobject(NeedsSet);

		// InitAbilityActorInfo after all attribute sets are registered
		ASC->InitAbilityActorInfo(Agent, Agent);

		// ── 3. UUWMemoryComponent (UWPsych) ──────────────────────────────────
		UWVillageScenarioLocal::AddComponent<UUWMemoryComponent>(Agent);

		// ── 4. UUWPsychEmotionComponent (UWPsych) ────────────────────────────
		UWVillageScenarioLocal::AddComponent<UUWPsychEmotionComponent>(Agent);

		// ── 5. UUWOpinionComponent (UWAI) ────────────────────────────────────
		UWVillageScenarioLocal::AddComponent<UUWOpinionComponent>(Agent);

		// ── 6. UUWPersonalityComponent (UWAI) ────────────────────────────────
		// Chosen over UUWPsychPersonalityComponent because UUWOpinionComponent and
		// UUWRpaiStateAdapter both read AI/UWPersonalityComponent.h — this is the
		// personality type the rest of UWAI consumes.
		UWVillageScenarioLocal::AddComponent<UUWPersonalityComponent>(Agent);

		// 7. UUWProcessComponent (UWSimulation) - value-over-time needs.
		// Declares Hunger + Fatigue as monotonic needs that rise over the run.
		// The harness advances these explicitly each step (deterministic); the
		// subsystem's 2 Hz self-tick timer never fires in a headless world.
		UUWProcessComponent* Proc =
			UWVillageScenarioLocal::AddComponent<UUWProcessComponent>(Agent);
		Proc->StartProcess(UWTags::Need_Hunger.GetTag(), 0.f);
		Proc->StartProcess(UWTags::Need_Fatigue.GetTag(), 0.f);

		// 8. Seeded contagion carrier (first agent only).
		// The component's BeginPlay (which self-registers + would self-tick) never
		// runs in a headless CreateWorld() world, so we register it with the
		// subsystem manually and seed the payload via a direct, RNG-free Infect().
		// The harness then drives spread+decay deterministically each step.
		if (i == 0)
		{
			UUWContagionComponent* Carrier =
				UWVillageScenarioLocal::AddComponent<UUWContagionComponent>(Agent);

			if (UUWContagionSubsystem* ContagionSub = World->GetSubsystem<UUWContagionSubsystem>())
			{
				ContagionSub->RegisterComponent(Carrier);
			}

			// Initial strength 1.0; decays via the fallback/registered rate each step.
			Carrier->Infect(UWTags::Contagion_Disease_Influenza.GetTag(),
			                FGameplayTag(), /*Strength=*/1.0f);
		}

		// Register with harness.
		FName AgentId = *FString::Printf(TEXT("Agent_%d"), i);
		Harness->RegisterAgent(AgentId, Agent);
		OutAgentIds.Add(AgentId);
	}

	// Seed the contagion subsystem's deterministic stream from the run seed so the
	// explicit-advance spread rolls are reproducible (decay is already RNG-free).
	if (UUWContagionSubsystem* ContagionSub = World->GetSubsystem<UUWContagionSubsystem>())
	{
		ContagionSub->SeedDeterministic(Config.Seed);
	}

	// =========================================================================
	// Spawn affordance objects
	// =========================================================================
	// Tags are native FNativeGameplayTag externs from UWInteractionTags.h.
	// We stamp actors with the tag's FName so any tag-querying code can find them.
	const FName EatTagName  = UWTags::Affordance_Eat.GetTag().GetTagName();
	const FName RestTagName = UWTags::Affordance_Rest.GetTag().GetTagName();
	const FName WorkTagName = UWTags::Affordance_Work.GetTag().GetTagName();

	// 3× food stations
	for (int32 i = 0; i < 3; ++i)
	{
		UWVillageScenarioLocal::SpawnAffordanceActor(World, Harness, EatTagName);
	}

	// 3× beds / sleeping spots
	for (int32 i = 0; i < 3; ++i)
	{
		UWVillageScenarioLocal::SpawnAffordanceActor(World, Harness, RestTagName);
	}

	// 2× workbenches / job sites
	for (int32 i = 0; i < 2; ++i)
	{
		UWVillageScenarioLocal::SpawnAffordanceActor(World, Harness, WorkTagName);
	}

	// ── 1× flammable crate ────────────────────────────────────────────────────
	// Bare actor with a UUWMaterialComponent whose MaterialTag is
	// UW.Material.Organic.Wood (combustible in the material registry). The tag is
	// assigned directly on the typed component — no reflection.
	{
		const float CrateX = static_cast<float>(Harness->RandRange(1500, 4000));
		const float CrateY = static_cast<float>(Harness->RandRange(-2000, 2000));

		FActorSpawnParameters CP;
		CP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* Crate = World->SpawnActor<AActor>(AActor::StaticClass(),
		                                          FVector(CrateX, CrateY, 0.f),
		                                          FRotator::ZeroRotator, CP);
		if (Crate)
		{
			Crate->Tags.Add(FName("Crate.Flammable"));

			UUWMaterialComponent* MatComp =
				UWVillageScenarioLocal::AddComponent<UUWMaterialComponent>(Crate);
			MatComp->MaterialTag = UWTags::Material_Organic_Wood.GetTag();

			// Thermal bridge: queries ThermoForge each explicit step and (in a
			// GameInstance-hosted world where the material registry can resolve a
			// combustible Wood def) flips Wood→Ash once temperature ≥ ignition.
			// In bare CreateWorld() there is no registry, so the deterministic
			// substrate signal is LastTemperatureC crossing the ignition point.
			// Fixed query knobs keep ComputeCurrentTemperatureAt deterministic.
			UUWThermalMaterialComponent* Thermal =
				UWVillageScenarioLocal::AddComponent<UUWThermalMaterialComponent>(Crate);
			Thermal->bWinter = false;
			Thermal->TimeHours = 12.0f;
			Thermal->WeatherAlpha01 = 0.5f;
			Harness->TrackThermalComponent(Thermal);

			// Deterministic heat source co-located with the crate. None falloff +
			// large radius → full IntensityCelsius at the crate (≈ +400 °C over a
			// ~31 °C summer-noon ambient, comfortably above any sane ignition point).
			FActorSpawnParameters HP;
			HP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AActor* HeatSource = World->SpawnActor<AActor>(AActor::StaticClass(),
			                                              FVector(CrateX, CrateY, 0.f),
			                                              FRotator::ZeroRotator, HP);
			if (HeatSource)
			{
				HeatSource->Tags.Add(FName("Heat.Source"));
				UThermoForgeSourceComponent* Src =
					UWVillageScenarioLocal::AddComponent<UThermoForgeSourceComponent>(HeatSource);
				Src->bEnabled = true;
				Src->Shape = EThermoSourceShape::Point;
				Src->Falloff = EThermoSourceFalloff::None;
				Src->RadiusCm = 100000.0f;
				Src->IntensityCelsius = 400.0f;
			}
		}
	}
}
