// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWStealthComponent.generated.h"

/**
 * Visibility level buckets for stealth detection.
 * Determines how easily AI can detect the character.
 */
UENUM(BlueprintType)
enum class EUWVisibilityLevel : uint8
{
	/** Fully concealed (hiding spot, tall grass) */
	Hidden    UMETA(DisplayName = "Hidden"),
	/** Hard to detect (crouched, dark area, slow movement) */
	Low       UMETA(DisplayName = "Low"),
	/** Normal visibility — standing still, no modifiers */
	Medium    UMETA(DisplayName = "Medium"),
	/** Easy to detect (running, lit area) */
	High      UMETA(DisplayName = "High"),
	/** Guaranteed detection (attacking, making noise, under spotlight) */
	Exposed   UMETA(DisplayName = "Exposed")
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWVisibilityChangedDelegate,
	EUWVisibilityLevel, OldLevel,
	EUWVisibilityLevel, NewLevel);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWDetectionChangedDelegate,
	float, OldValue,
	float, NewValue);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWFullyDetectedDelegate,
	AActor*, Detector);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWSuspicionRaisedDelegate,
	AActor*, Detector);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWBecameHiddenDelegate);

/**
 * UUWStealthComponent - Player-side visibility/detection system for stealth gameplay.
 *
 * Calculates a composite visibility score from movement state, lighting, hiding spots, and noise.
 * AI systems (SecurityCamera, NPC perception) read GetVisibilityScore() and call
 * IncrementDetection() to build up per-detector awareness. Multiple NPCs can track the
 * same player simultaneously with independent detection progress.
 *
 * Replication: DetectionValue and VisibilityLevel replicate to the owning client only
 * (COND_OwnerOnly) for HUD display. Other clients never receive stealth info.
 *
 * Integration points (callers, NOT modified by this file):
 * - AUWHidingSpot (UWGameplay module): overlap -> SetInHidingSpot(true/false)
 * - AUWSecurityCamera (UWGameplay module): FOV check -> IncrementDetection() per tick
 * - AI perception (UWAI module): reads GetVisibilityScore() to modify sight stimulus strength
 * - AUWCharacter (UWCharacter module): tick auto-reads crouch/sprint from CharacterMovementComponent
 * - ULightAwarenessComponent (AKKAYA plugin): OnLightAwarenessComponentUpdated -> feed SetLightLevel()
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWCHARACTER_API UUWStealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWStealthComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	// ========================================================================
	// Visibility Settings
	// ========================================================================

	/** Base visibility when standing still with no modifiers (0=invisible, 1=fully visible) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Stealth|Visibility",
		meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BaseVisibility = 0.5f;

	// ---- Additive Modifiers (clamped to final 0-1) ----

	/** Applied while crouching (typically negative) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Stealth|Modifiers")
	float CrouchModifier = -0.3f;

	/** Applied while sprinting (typically positive) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Stealth|Modifiers")
	float SprintModifier = 0.3f;

	/** Applied when in a dark area (typically negative) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Stealth|Modifiers")
	float DarknessModifier = -0.2f;

	/** Applied when under spotlights / bright area (typically positive) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Stealth|Modifiers")
	float LightModifier = 0.2f;

	/** Noise modifier from weapons, footsteps, etc. Set via MakeNoise(). Decays over time. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Stealth|Modifiers")
	float NoiseModifier = 0.0f;

	/** Applied when inside a hiding spot (large negative) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Stealth|Modifiers")
	float HidingSpotModifier = -0.8f;

	// ========================================================================
	// Detection Settings
	// ========================================================================

	/** How fast NPCs build detection progress per second while having LOS */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Stealth|Detection",
		meta = (ClampMin = "0.01"))
	float DetectionRate = 0.5f;

	/** How fast detection progress decays per second when no NPC has LOS */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Stealth|Detection",
		meta = (ClampMin = "0.01"))
	float DetectionDecayRate = 0.3f;

	/** Detection progress above this value = fully detected (alert state) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Stealth|Detection",
		meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DetectionThreshold = 0.8f;

	/** Detection progress above this value = suspicious (investigate state) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Stealth|Detection",
		meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SuspicionThreshold = 0.4f;

	// ========================================================================
	// Replicated State (OwnerOnly)
	// ========================================================================

	/** Aggregate detection value across all detectors. 0=invisible, 1=fully detected.
	 *  Replicates to owning client only (for HUD stealth meters). */
	UPROPERTY(ReplicatedUsing = OnRep_DetectionValue, BlueprintReadOnly, Category = "UW|Stealth|State")
	float DetectionValue = 0.0f;

	/** Current visibility bucket derived from modifiers.
	 *  Replicates to owning client only. */
	UPROPERTY(ReplicatedUsing = OnRep_VisibilityLevel, BlueprintReadOnly, Category = "UW|Stealth|State")
	EUWVisibilityLevel VisibilityLevel = EUWVisibilityLevel::Medium;

	/** True when any detector has exceeded DetectionThreshold */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Stealth|State")
	bool bFullyDetected = false;

	/** True when any detector has exceeded SuspicionThreshold but not DetectionThreshold */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Stealth|State")
	bool bSuspicious = false;

	// ========================================================================
	// Current State Inputs (set each tick or externally)
	// ========================================================================

	/** Whether the character is currently crouching. Auto-read from CharacterMovementComponent. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Stealth|Input")
	bool bIsCrouching = false;

	/** Whether the character is currently sprinting. Auto-read from CharacterMovementComponent. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Stealth|Input")
	bool bIsSprinting = false;

	/** Whether the character is in a dark area. Set externally via SetInDarkness() or SetLightLevel(). */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Stealth|Input")
	bool bInDarkness = false;

	/** Whether the character is in a bright / lit area. Set externally via SetInLight() or SetLightLevel(). */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Stealth|Input")
	bool bInLight = false;

	/** Whether the character is inside a hiding spot. Set by AUWHidingSpot overlap. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Stealth|Input")
	bool bInHidingSpot = false;

	/** Whether the character is currently attacking (forces Exposed). Set via ForceExposed(). */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Stealth|Input")
	bool bIsAttacking = false;

	// ========================================================================
	// Delegates
	// ========================================================================

	/** Fired when the visibility level bucket changes */
	UPROPERTY(BlueprintAssignable, Category = "UW|Stealth|Events")
	FUWVisibilityChangedDelegate OnVisibilityChanged;

	/** Fired when aggregate detection value changes */
	UPROPERTY(BlueprintAssignable, Category = "UW|Stealth|Events")
	FUWDetectionChangedDelegate OnDetectionChanged;

	/** Fired when a specific detector exceeds DetectionThreshold */
	UPROPERTY(BlueprintAssignable, Category = "UW|Stealth|Events")
	FUWFullyDetectedDelegate OnFullyDetected;

	/** Fired when a specific detector exceeds SuspicionThreshold */
	UPROPERTY(BlueprintAssignable, Category = "UW|Stealth|Events")
	FUWSuspicionRaisedDelegate OnSuspicionRaised;

	/** Fired when the character becomes fully Hidden (all detectors below SuspicionThreshold) */
	UPROPERTY(BlueprintAssignable, Category = "UW|Stealth|Events")
	FUWBecameHiddenDelegate OnBecameHidden;

	// ========================================================================
	// Public Methods
	// ========================================================================

	/** Returns the current visibility score (0-1) computed from all active modifiers.
	 *  AI perception can multiply this into sight radius/strength. */
	UFUNCTION(BlueprintPure, Category = "UW|Stealth")
	float GetVisibilityScore() const;

	/** Returns the current visibility level bucket. */
	UFUNCTION(BlueprintPure, Category = "UW|Stealth")
	EUWVisibilityLevel GetVisibilityLevel() const { return VisibilityLevel; }

	/** Returns the aggregate detection value (0-1). */
	UFUNCTION(BlueprintPure, Category = "UW|Stealth")
	float GetDetectionValue() const { return DetectionValue; }

	/** Called by AI/SecurityCamera each tick while they have line of sight.
	 *  Increments the per-detector progress and fires delegates on threshold crossings.
	 *  @param DeltaTime Frame delta
	 *  @param Detector The actor performing detection (NPC, camera, etc.) */
	UFUNCTION(BlueprintCallable, Category = "UW|Stealth")
	void IncrementDetection(float DeltaTime, AActor* Detector);

	/** Called each tick for detectors that have lost line of sight, or called
	 *  automatically in TickComponent for stale detectors.
	 *  @param DeltaTime Frame delta */
	UFUNCTION(BlueprintCallable, Category = "UW|Stealth")
	void DecrementDetection(float DeltaTime);

	/** Called by AUWHidingSpot on overlap begin/end.
	 *  @param bHiding True when entering the hiding spot, false when leaving */
	UFUNCTION(BlueprintCallable, Category = "UW|Stealth")
	void SetInHidingSpot(bool bHiding);

	/** Called by light awareness systems or zone triggers.
	 *  @param bDark True when in a dark area */
	UFUNCTION(BlueprintCallable, Category = "UW|Stealth")
	void SetInDarkness(bool bDark);

	/** Called by light awareness systems or zone triggers.
	 *  @param bLit True when under a spotlight or bright area */
	UFUNCTION(BlueprintCallable, Category = "UW|Stealth")
	void SetInLight(bool bLit);

	/** Convenience: set both darkness/light from a 0-1 light level value.
	 *  < 0.3 = dark, > 0.7 = lit, else neither.
	 *  Intended for use with AKKAYA LightAwarenessComponent's OnLightAwarenessComponentUpdated. */
	UFUNCTION(BlueprintCallable, Category = "UW|Stealth")
	void SetLightLevel(float LightValue);

	/** Temporarily increase noise modifier for a duration.
	 *  Noise stacks additively and decays linearly.
	 *  @param NoiseLevel Amount to add (0-1 range recommended)
	 *  @param Duration How long before this noise contribution fully decays */
	UFUNCTION(BlueprintCallable, Category = "UW|Stealth")
	void MakeNoise(float NoiseLevel, float Duration);

	/** Force the character into Exposed visibility for a duration (e.g., attacking, firing weapon).
	 *  @param Duration Seconds to remain exposed. 0 = single frame. */
	UFUNCTION(BlueprintCallable, Category = "UW|Stealth")
	void ForceExposed(float Duration);

	/** Check if a specific detector has built up any detection progress.
	 *  @param Detector The actor to query
	 *  @return True if this detector's progress exceeds SuspicionThreshold */
	UFUNCTION(BlueprintPure, Category = "UW|Stealth")
	bool IsDetectedBy(AActor* Detector) const;

	/** Get the detection progress for a specific detector (0-1).
	 *  Returns 0 if the detector is not tracking this character. */
	UFUNCTION(BlueprintPure, Category = "UW|Stealth")
	float GetDetectionProgressFor(AActor* Detector) const;

	/** Reset all detection progress. Useful on respawn or stealth ability activation. */
	UFUNCTION(BlueprintCallable, Category = "UW|Stealth")
	void ResetDetection();

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_DetectionValue();

	UFUNCTION()
	void OnRep_VisibilityLevel();

private:
	// ========================================================================
	// Per-Detector Tracking
	// ========================================================================

	/** Maps each detecting actor to its independent detection progress (0-1).
	 *  Multiple NPCs / cameras can track the same player simultaneously. */
	TMap<TWeakObjectPtr<AActor>, float> DetectorProgress;

	/** Tracks which detectors called IncrementDetection() this frame.
	 *  Used to auto-decay stale detectors in TickComponent. */
	TSet<TWeakObjectPtr<AActor>> ActiveDetectorsThisFrame;

	// ========================================================================
	// Noise Tracking
	// ========================================================================

	/** Individual noise contributions with remaining durations. */
	struct FNoiseEntry
	{
		float NoiseLevel;   // Original noise amount
		float Remaining;    // Seconds remaining
		float Duration;     // Original duration (for linear decay)
	};
	TArray<FNoiseEntry> ActiveNoiseEntries;

	// ========================================================================
	// Forced Exposed
	// ========================================================================

	/** Remaining time for forced exposed state. <=0 means not forced. */
	float ForceExposedRemaining = 0.0f;

	// ========================================================================
	// Cached Previous State (for delegate firing)
	// ========================================================================

	EUWVisibilityLevel PreviousVisibilityLevel = EUWVisibilityLevel::Medium;
	float PreviousDetectionValue = 0.0f;
	bool bWasFullyDetected = false;
	bool bWasSuspicious = false;

	// ========================================================================
	// Internal Methods
	// ========================================================================

	/** Evaluate all modifiers and update VisibilityLevel. Called each tick on authority. */
	void CalculateVisibility();

	/** Compute raw visibility score from current modifiers (0-1 clamped). */
	float ComputeRawVisibilityScore() const;

	/** Compute aggregate DetectionValue from all per-detector progress values. */
	void UpdateAggregateDetection();

	/** Clean up stale detector entries (null weak pointers). */
	void CleanupStaleDetectors();

	/** Update noise entries, decaying and removing expired ones. */
	void UpdateNoise(float DeltaTime);

	/** Auto-read movement state from the owning character's CharacterMovementComponent. */
	void ReadMovementState();

	/** Convert a raw 0-1 score to an EUWVisibilityLevel bucket. */
	static EUWVisibilityLevel ScoreToLevel(float Score);
};
