// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWReflectiveComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPersonalityDriftDelegate,
	FGameplayTag, SpectrumTag, float, NewValue);

/**
 * UUWReflectiveComponent — Memory analysis and personality drift (Tier 4).
 *
 * Periodically analyzes episodic memory to:
 * 1. Derive patterns (combat-heavy, social-heavy, exploration-heavy)
 * 2. Gradually drift personality spectra based on experience
 * 3. Future: LLM-assisted semantic knowledge derivation
 *
 * Personality drift rules:
 *   Combat-heavy → RiskTolerance up, Stability up (battle-hardened)
 *   Social-heavy → Warmth/Trust drift toward average of interactions
 *   Betrayed → Trust down
 *   All drifts clamped to ±MaxDriftPerCycle per spectrum per cycle
 *
 * This component has low tick frequency (default 5 min) and should only
 * be active at Tier 4 (closest NPCs to player).
 */
UCLASS(ClassGroup = (AI), meta = (BlueprintSpawnableComponent))
class UWAI_API UUWReflectiveComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWReflectiveComponent();

	/** Analysis interval in seconds. Default 300 = 5 min. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Reflective",
		meta = (ClampMin = 10.0))
	float AnalysisInterval = 300.0f;

	/** Max personality drift per analysis cycle per spectrum. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Reflective",
		meta = (ClampMin = 0.0, ClampMax = 0.05))
	float MaxDriftPerCycle = 0.01f;

	/** Trigger an immediate reflection cycle. */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Reflective")
	void Reflect();

	UPROPERTY(BlueprintAssignable, Category = "UW|AI|Reflective")
	FUWPersonalityDriftDelegate OnPersonalityDrifted;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	float AnalysisTimer = 0.0f;

	/** Analyze recent episodes and drift personality. */
	void AnalyzeAndDrift();
};
