// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWTensionManagerComponent.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogUWHorror, Log, All);

/**
 * Tension phase FSM — inspired by L4D AI Director.
 * Calm → BuildUp → Peak → Sustain → Fade → Calm
 */
UENUM(BlueprintType)
enum class EUWTensionPhase : uint8
{
	Calm,
	BuildUp,
	Peak,
	Sustain,
	Fade
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPhaseChangedDelegate, EUWTensionPhase, NewPhase, EUWTensionPhase, OldPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWTensionPeakDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWTensionReleaseDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPlayerTensionChangedDelegate, APlayerController*, PlayerController, float, NewTension);

/**
 * Horror pacing director — attach to GameState.
 * Tracks per-player tension, computes a global average, and drives
 * an L4D-style FSM (Calm → BuildUp → Peak → Sustain → Fade).
 * Use ShouldSpawnThreat() / ShouldRetreatThreat() from your
 * spawning systems to let the director control encounter pacing.
 *
 * Inspired by Alien: Isolation (menace gauge) and Left 4 Dead (AI Director).
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWTensionManagerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWTensionManagerComponent();

	// ========== Properties ==========

	/** Current global tension (0-1), averaged across all tracked players */
	UPROPERTY(BlueprintReadOnly, Category = "UW Horror|Tension")
	float GlobalTension = 0.0f;

	/** Current phase of the tension FSM */
	UPROPERTY(BlueprintReadOnly, Category = "UW Horror|Tension")
	EUWTensionPhase CurrentPhase = EUWTensionPhase::Calm;

	/** Tension decay rate per second during Calm/Fade phases */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Horror|Tension", meta = (ClampMin = "0.0"))
	float TensionDecayRate = 0.03f;

	/** Tension above this transitions from Calm to BuildUp */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Horror|Tension", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BuildUpThreshold = 0.3f;

	/** Tension above this transitions from BuildUp to Peak */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Horror|Tension", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PeakThreshold = 0.7f;

	/** Maximum seconds at Peak before forced transition to Fade */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Horror|Tension", meta = (ClampMin = "1.0"))
	float PeakDuration = 15.0f;

	/** Duration of forced calm in Fade phase (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Horror|Tension", meta = (ClampMin = "1.0"))
	float FadeDuration = 20.0f;

	/** Minimum seconds in Calm before allowing BuildUp */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Horror|Tension", meta = (ClampMin = "0.0"))
	float MinCalmDuration = 30.0f;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW Horror|Events")
	FUWPhaseChangedDelegate OnPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW Horror|Events")
	FUWTensionPeakDelegate OnTensionPeak;

	UPROPERTY(BlueprintAssignable, Category = "UW Horror|Events")
	FUWTensionReleaseDelegate OnTensionRelease;

	UPROPERTY(BlueprintAssignable, Category = "UW Horror|Events")
	FUWPlayerTensionChangedDelegate OnPlayerTensionChanged;

	// ========== Functions ==========

	/** Increase tension for a specific player */
	UFUNCTION(BlueprintCallable, Category = "UW Horror|Tension")
	void AddTension(APlayerController* InPC, float InAmount);

	/** Increase tension for all tracked players */
	UFUNCTION(BlueprintCallable, Category = "UW Horror|Tension")
	void AddGlobalTension(float InAmount);

	/** Get the tension value for a specific player (0 if not tracked) */
	UFUNCTION(BlueprintPure, Category = "UW Horror|Tension")
	float GetPlayerTension(APlayerController* InPC) const;

	/** Get the current global tension average */
	UFUNCTION(BlueprintPure, Category = "UW Horror|Tension")
	float GetGlobalTension() const;

	/** Get the current tension phase */
	UFUNCTION(BlueprintPure, Category = "UW Horror|Tension")
	EUWTensionPhase GetCurrentPhase() const;

	/** Should a new threat be spawned? True if BuildUp and enough calm time has passed */
	UFUNCTION(BlueprintPure, Category = "UW Horror|Tension")
	bool ShouldSpawnThreat() const;

	/** Should the current threat retreat? True if Peak exceeded duration or in Fade */
	UFUNCTION(BlueprintPure, Category = "UW Horror|Tension")
	bool ShouldRetreatThreat() const;

	/** How intense the next encounter should be (0-1 multiplier based on tension) */
	UFUNCTION(BlueprintPure, Category = "UW Horror|Tension")
	float GetEncounterIntensityMultiplier() const;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Per-player tension values */
	TMap<TWeakObjectPtr<APlayerController>, float> PlayerTensionMap;

	/** Phase timers */
	float PeakTimer = 0.0f;
	float FadeTimer = 0.0f;
	float CalmTimer = 0.0f;

	/** Whether calm duration requirement has been satisfied at least once */
	bool bCalmDurationSatisfied = false;

	/** Recalculate GlobalTension from player map, decay per-player values */
	void UpdateTension(float DeltaTime);

	/** Run the phase state machine */
	void UpdatePhase(float DeltaTime);

	/** Helper to transition phase and fire delegates */
	void SetPhase(EUWTensionPhase InNewPhase);

	/** Clean up stale (garbage-collected) player entries */
	void PruneStaleEntries();
};
