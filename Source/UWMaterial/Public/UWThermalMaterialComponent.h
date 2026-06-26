// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWThermalMaterialComponent — bridges ThermoForge → UWMaterial phase changes.
//
// On the server, periodically queries UThermoForgeSubsystem for the current
// temperature at the owner's location, compares it against the sibling
// UUWMaterialComponent's MaterialDef phase points, and on threshold crossing:
//   1. Swaps MaterialTag (Solid.Iron → Liquid.Iron, etc.)
//   2. Broadcasts UW.Event.PhaseTransition.* via UGameplayMessageSubsystem
//      with an FUWReactionMessage payload, so reaction rules can react.
//
// Architectural rules followed (see arch doc section 10):
//   * State lives in UUWMaterialComponent::MaterialTag (no parallel store).
//   * Behaviour lives in UUWMaterialDef (no hardcoded material logic).
//   * Events route through GameplayMessageSubsystem (no direct subsystem calls).
//   * Server-authoritative; clients pick up the change via MaterialTag rep.
//   * Fails soft if ThermoForge subsystem absent — logs warning, skips tick.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWThermalMaterialComponent.generated.h"

class UUWMaterialComponent;
class UUWMaterialDef;

/** Broadcast on phase transition. EventTag is UW.Event.PhaseTransition.{Melt|Freeze|Ignite|Vaporize}. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnPhaseTransition, FGameplayTag, TransitionEventTag, FGameplayTag, NewMaterialTag);

UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWMATERIAL_API UUWThermalMaterialComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWThermalMaterialComponent();

	/** Query interval (seconds). 2.0 ≈ 0.5 Hz — sufficient for most thermal gameplay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Thermal")
	float QueryIntervalSec = 2.0f;

	/** Last queried temperature in °C (for debug / Blueprint display). */
	UPROPERTY(BlueprintReadOnly, Category = "Thermal")
	float LastTemperatureC = 20.f;

	/** Pass-through to UThermoForgeSubsystem::ComputeCurrentTemperatureAt(). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Thermal|Query")
	bool bWinter = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Thermal|Query")
	float TimeHours = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Thermal|Query")
	float WeatherAlpha01 = 0.5f;

	/** Fires when this component triggers a phase transition. */
	UPROPERTY(BlueprintAssignable, Category = "Thermal")
	FUWOnPhaseTransition OnPhaseTransition;

	// UActorComponent
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/**
	 * Explicit, deterministic advance for the seeded sim harness.
	 *
	 * The threshold check is a stateless query of ThermoForge temperature vs the
	 * material def's phase points, so DeltaSeconds does NOT affect the outcome —
	 * it is accepted only to match the uniform Advance(dt) substrate API and is
	 * intentionally unused (no fabricated dt integration). Pure function of world
	 * state; no RNG, no wall-clock.
	 *
	 * Runs with forced authority: the headless harness IS the authority, and a
	 * bare CreateWorld() actor may report no net authority, so the explicit path
	 * bypasses the authority guard. The timer path keeps its guard intact.
	 */
	UFUNCTION(BlueprintCallable, Category = "Thermal")
	void AdvanceDeterministic(float DeltaSeconds);

private:
	/** Timer handle for the periodic temperature query. Server-only. */
	FTimerHandle QueryTimer;

	/** Cached sibling pointer — looked up lazily. */
	UPROPERTY(Transient)
	TWeakObjectPtr<UUWMaterialComponent> CachedMaterialComp;

	/** Timer entry point — server-authority-gated query+transition. */
	void QueryAndCheckTransition();

	/**
	 * Query temp, evaluate thresholds, dispatch transition if any. When
	 * bForceAuthority is false the owner's HasAuthority() is required (timer path);
	 * when true the authority guard is skipped (explicit harness-driven path).
	 */
	void RunThermalStep(bool bForceAuthority);

	/** Resolve the sibling UUWMaterialComponent (cached after first hit). */
	UUWMaterialComponent* ResolveMaterialComp();

	/**
	 * Apply the transition: swap MaterialTag on the sibling component and
	 * broadcast an FUWReactionMessage on the GameplayMessageSubsystem channel
	 * matching EventTag. Server-only.
	 */
	void BroadcastPhaseTransition(FGameplayTag EventTag, FGameplayTag OldMat, FGameplayTag NewMat);
};
