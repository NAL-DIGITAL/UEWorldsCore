// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "Feedback/UWFeedbackTypes.h"
#include "UWFeedbackSubsystem.generated.h"

class UUWJuiceProfile;
class USoundBase;
class APlayerController;
class APlayerCameraManager;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnFeedbackTriggered, FGameplayTag, EventTag, EUWFeedbackType, EffectType);

/**
 * UUWFeedbackSubsystem — centralized game-juice execution engine.
 *
 * Reads feedback rules from an active UUWJuiceProfile and applies screen shake,
 * hit-stop, camera kick, slow motion, particles, sound, chromatic aberration,
 * FOV punch, and gamepad rumble in response to gameplay event tags.
 *
 * Usage:
 *   UUWFeedbackSubsystem* FS = UUWFeedbackSubsystem::Get(GetWorld());
 *   FS->SetProfile(MyJuiceProfile);
 *   FS->TriggerFeedback(UWTags::Score_Kill, Killer, Victim, HitLocation);
 *
 * All time-based effects (hit-stop, slow-motion, camera kicks, chromatic aberration,
 * FOV punches) are tracked and smoothly restored each tick.
 */
UCLASS()
class UWGAMEPLAY_API UUWFeedbackSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	// ========== Lifecycle ==========

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// ========== Static Accessor ==========

	/** Convenience accessor — returns nullptr if the world has no subsystem. */
	UFUNCTION(BlueprintPure, Category = "UW Feedback", meta = (WorldContext = "WorldContextObject"))
	static UUWFeedbackSubsystem* Get(const UObject* WorldContextObject);

	// ========== Profile Management ==========

	/** Set the active juice profile. Pass nullptr to disable all feedback. */
	UFUNCTION(BlueprintCallable, Category = "UW Feedback|Profile")
	void SetProfile(UUWJuiceProfile* NewProfile);

	/** Get the currently active juice profile. */
	UFUNCTION(BlueprintPure, Category = "UW Feedback|Profile")
	UUWJuiceProfile* GetProfile() const;

	// ========== Trigger Feedback ==========

	/**
	 * Trigger feedback effects for a gameplay event.
	 * Looks up matching rules in the active profile and applies each effect
	 * to the appropriate recipients (instigator, target, or all players).
	 *
	 * @param EventTag   Gameplay tag identifying the event (e.g. UW.Event.Kill)
	 * @param Instigator Actor that caused the event (can be nullptr)
	 * @param Target     Actor that received the event (can be nullptr)
	 * @param Location   World-space location of the event (for distance attenuation)
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Feedback")
	void TriggerFeedback(FGameplayTag EventTag, AActor* Instigator, AActor* Target, FVector Location);

	// ========== Individual Effect Execution ==========

	/** Apply a camera shake to a specific player controller. */
	UFUNCTION(BlueprintCallable, Category = "UW Feedback|Effects")
	void ApplyScreenShake(APlayerController* PC, const FUWScreenShakeConfig& Config, FVector SourceLocation);

	/** Apply a global hit-stop (brief time dilation freeze). */
	UFUNCTION(BlueprintCallable, Category = "UW Feedback|Effects")
	void ApplyHitStop(const FUWHitStopConfig& Config);

	/** Apply a rotational camera kick to a specific player controller. */
	UFUNCTION(BlueprintCallable, Category = "UW Feedback|Effects")
	void ApplyCameraKick(APlayerController* PC, const FUWCameraKickConfig& Config);

	/** Apply smooth slow-motion with ramp in/out. */
	UFUNCTION(BlueprintCallable, Category = "UW Feedback|Effects")
	void ApplySlowMotion(const FUWSlowMotionConfig& Config);

	/**
	 * Spawn a Niagara particle burst at a world location.
	 * Accepts UObject* to avoid compile-time Niagara dependency; at runtime
	 * the object must be a UNiagaraSystem or the call is silently ignored.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Feedback|Effects")
	void SpawnParticleBurst(UObject* System, FVector Location, FRotator Rotation);

	/** Play a feedback sound at a world location. */
	UFUNCTION(BlueprintCallable, Category = "UW Feedback|Effects")
	void PlayFeedbackSound(USoundBase* Sound, FVector Location);

	/** Apply post-process chromatic aberration to a player's camera. */
	UFUNCTION(BlueprintCallable, Category = "UW Feedback|Effects")
	void ApplyChromaticAberration(APlayerController* PC, float Intensity, float Duration);

	/** Apply an FOV punch (temporary FOV increase then snap-back). */
	UFUNCTION(BlueprintCallable, Category = "UW Feedback|Effects")
	void ApplyFOVPunch(APlayerController* PC, float Amount, float Duration);

	/** Trigger gamepad rumble/haptics on a player controller. */
	UFUNCTION(BlueprintCallable, Category = "UW Feedback|Effects")
	void ApplyRumble(APlayerController* PC, float Intensity, float Duration);

	// ========== Global Settings ==========

	/**
	 * Set a global intensity multiplier (0 = no effects, 1 = normal, 2 = intense).
	 * Combines with the profile's own GlobalIntensityMultiplier.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Feedback|Settings")
	void SetGlobalIntensity(float NewMultiplier);

	/** Get the current global intensity multiplier. */
	UFUNCTION(BlueprintPure, Category = "UW Feedback|Settings")
	float GetGlobalIntensity() const { return GlobalIntensityMultiplier; }

	/** Enable or disable all feedback effects globally. */
	UFUNCTION(BlueprintCallable, Category = "UW Feedback|Settings")
	void EnableFeedback(bool bEnable);

	/** Check whether feedback is currently enabled. */
	UFUNCTION(BlueprintPure, Category = "UW Feedback|Settings")
	bool IsFeedbackEnabled() const { return bFeedbackEnabled; }

	// ========== Delegates ==========

	/** Broadcast each time a feedback effect is applied. */
	UPROPERTY(BlueprintAssignable, Category = "UW Feedback|Events")
	FUWOnFeedbackTriggered OnFeedbackTriggered;

private:

	// ========== Profile ==========

	UPROPERTY()
	TObjectPtr<UUWJuiceProfile> ActiveProfile;

	// ========== Global Settings ==========

	/** User-facing intensity multiplier (accessibility). */
	float GlobalIntensityMultiplier = 1.0f;

	/** Master enable/disable toggle. */
	bool bFeedbackEnabled = true;

	// ========== Cooldown Tracking ==========

	/** Per-rule cooldown: maps TriggerTag → last world-time it was triggered. */
	TMap<FGameplayTag, double> LastTriggerTimes;

	/** Check whether a rule's cooldown has elapsed. */
	bool IsRuleOnCooldown(const FUWFeedbackRule& Rule) const;

	/** Record the current time for a rule's cooldown. */
	void RecordRuleTrigger(const FUWFeedbackRule& Rule);

	// ========== Active Time-Dilation Effects ==========

	/**
	 * Tracks a single time-dilation override (hit-stop or slow-motion).
	 * The subsystem manages a stack of these — the lowest dilation wins
	 * and original dilation is restored when all effects expire.
	 */
	struct FActiveTimeDilation
	{
		float TargetDilation;
		float RemainingTime;
		/** For slow motion: phase tracking (ramp-in, sustain, ramp-out). */
		enum class EPhase : uint8 { RampIn, Sustain, RampOut, Done };
		EPhase Phase = EPhase::Sustain;
		float RampInTime = 0.0f;
		float RampOutTime = 0.0f;
		float TotalSustainTime = 0.0f;
		float PhaseElapsed = 0.0f;
		bool bIsSlowMotion = false; // false = hit-stop (instant on/off)
	};

	TArray<FActiveTimeDilation> ActiveTimeDilations;

	/** The world's time dilation before any feedback effects were applied. */
	float BaseTimeDilation = 1.0f;

	/** Whether we currently have an active time-dilation override. */
	bool bTimeDilationActive = false;

	/** Tick all active time-dilation effects and apply the result. */
	void TickTimeDilation(float RealDeltaTime);

	// ========== Active Camera Kicks ==========

	struct FActiveCameraKick
	{
		TWeakObjectPtr<APlayerController> PC;
		FVector Direction;      // Remaining kick to apply
		float RecoverySpeed;
	};

	TArray<FActiveCameraKick> ActiveCameraKicks;

	/** Tick camera kick recovery. */
	void TickCameraKicks(float DeltaTime);

	// ========== Active Chromatic Aberration Effects ==========

	struct FActiveChromaticAberration
	{
		TWeakObjectPtr<APlayerController> PC;
		float Intensity;
		float RemainingTime;
		float TotalDuration;
	};

	TArray<FActiveChromaticAberration> ActiveChromaticAberrations;

	/** Tick chromatic aberration fade-out. */
	void TickChromaticAberration(float DeltaTime);

	// ========== Active FOV Punches ==========

	struct FActiveFOVPunch
	{
		TWeakObjectPtr<APlayerController> PC;
		float Amount;
		float RemainingTime;
		float TotalDuration;
		float CurrentOffset;   // Current applied FOV offset (ramps down)
	};

	TArray<FActiveFOVPunch> ActiveFOVPunches;

	/** Tick FOV punch recovery. */
	void TickFOVPunches(float DeltaTime);

	// ========== Helpers ==========

	/** Get the effective intensity multiplier (global * profile). */
	float GetEffectiveIntensity() const;

	/** Apply a single effect to a player controller. */
	void ApplyEffectToPlayer(APlayerController* PC, const FUWFeedbackEffect& Effect, FVector Location);

	/** Gather relevant player controllers based on rule targeting flags. */
	TArray<APlayerController*> GatherTargetControllers(const FUWFeedbackRule& Rule, AActor* Instigator, AActor* Target) const;

	/** Restore world time dilation to base. */
	void RestoreTimeDilation();

	/** Handler for FUWCoreDelegates::OnGameFeedbackRequested (cross-module from UWCharacter) */
	void HandleGameFeedbackRequested(FGameplayTag EventTag, AActor* Instigator, AActor* Target, FVector Location);
};
