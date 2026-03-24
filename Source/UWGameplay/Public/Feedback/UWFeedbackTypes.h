// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWFeedbackTypes.generated.h"

class UNiagaraSystem;
class USoundBase;

/**
 * The type of feedback effect to apply.
 */
UENUM(BlueprintType)
enum class EUWFeedbackType : uint8
{
	ScreenShake          UMETA(DisplayName = "Screen Shake"),
	HitStop              UMETA(DisplayName = "Hit Stop"),
	CameraKick           UMETA(DisplayName = "Camera Kick"),
	ParticleBurst        UMETA(DisplayName = "Particle Burst"),
	SoundCue             UMETA(DisplayName = "Sound Cue"),
	SlowMotion           UMETA(DisplayName = "Slow Motion"),
	ChromaticAberration  UMETA(DisplayName = "Chromatic Aberration"),
	FOVPunch             UMETA(DisplayName = "FOV Punch"),
	Rumble               UMETA(DisplayName = "Rumble")
};

// ============================================================================
// Config Structs — one per effect type with tunable parameters
// ============================================================================

/**
 * FUWScreenShakeConfig — parameters for camera shake feedback.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWScreenShakeConfig
{
	GENERATED_BODY()

	/** Shake intensity in 0-1 range. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|ScreenShake", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Intensity = 0.5f;

	/** How long the shake lasts in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|ScreenShake", meta = (ClampMin = "0.0"))
	float Duration = 0.2f;

	/** Exponential falloff rate — higher values fade faster. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|ScreenShake", meta = (ClampMin = "0.1"))
	float Falloff = 2.0f;

	/** If true, intensity decreases with distance from the source. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|ScreenShake")
	bool bScaleWithDistance = true;

	/** Maximum distance beyond which no shake is applied. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|ScreenShake", meta = (ClampMin = "0.0", EditCondition = "bScaleWithDistance"))
	float MaxDistance = 5000.0f;
};

/**
 * FUWHitStopConfig — brief time-dilation freeze on impact.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWHitStopConfig
{
	GENERATED_BODY()

	/** Duration of the hit stop in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|HitStop", meta = (ClampMin = "0.0"))
	float Duration = 0.05f;

	/** Time dilation during the stop (0 = full freeze, 1 = normal). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|HitStop", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TimeDilation = 0.01f;
};

/**
 * FUWCameraKickConfig — momentary rotational impulse to the camera.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWCameraKickConfig
{
	GENERATED_BODY()

	/** Kick direction in camera-relative pitch/yaw/roll degrees. Y = up kick. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|CameraKick")
	FVector Direction = FVector(0.0f, -5.0f, 0.0f);

	/** Speed at which the camera returns to its original rotation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|CameraKick", meta = (ClampMin = "0.1"))
	float RecoverySpeed = 10.0f;
};

/**
 * FUWSlowMotionConfig — smooth time dilation ramp for dramatic moments.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWSlowMotionConfig
{
	GENERATED_BODY()

	/** Target time dilation (0.3 = 30% speed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|SlowMotion", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float TimeDilation = 0.3f;

	/** Total duration of the slow-motion effect in seconds (real-time). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|SlowMotion", meta = (ClampMin = "0.0"))
	float Duration = 0.5f;

	/** Time to ramp from current dilation to target (real-time seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|SlowMotion", meta = (ClampMin = "0.0"))
	float RampInTime = 0.1f;

	/** Time to ramp from target dilation back to normal (real-time seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|SlowMotion", meta = (ClampMin = "0.0"))
	float RampOutTime = 0.3f;
};

// ============================================================================
// Composite Effect — wraps one specific effect type with all its parameters
// ============================================================================

/**
 * FUWFeedbackEffect — a single feedback effect with type-specific configuration.
 * Only the config matching EffectType is used at runtime.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWFeedbackEffect
{
	GENERATED_BODY()

	/** Which type of feedback this effect represents. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback")
	EUWFeedbackType EffectType = EUWFeedbackType::ScreenShake;

	// --- Type-specific configs (only the one matching EffectType is evaluated) ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|ScreenShake", meta = (EditCondition = "EffectType == EUWFeedbackType::ScreenShake", EditConditionHides))
	FUWScreenShakeConfig ScreenShake;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|HitStop", meta = (EditCondition = "EffectType == EUWFeedbackType::HitStop", EditConditionHides))
	FUWHitStopConfig HitStop;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|CameraKick", meta = (EditCondition = "EffectType == EUWFeedbackType::CameraKick", EditConditionHides))
	FUWCameraKickConfig CameraKick;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|SlowMotion", meta = (EditCondition = "EffectType == EUWFeedbackType::SlowMotion", EditConditionHides))
	FUWSlowMotionConfig SlowMotion;

	/** Niagara system to spawn for ParticleBurst effects. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|Particles", meta = (EditCondition = "EffectType == EUWFeedbackType::ParticleBurst", EditConditionHides))
	TSoftObjectPtr<UNiagaraSystem> ParticleSystem;

	/** Sound to play for SoundCue effects. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|Sound", meta = (EditCondition = "EffectType == EUWFeedbackType::SoundCue", EditConditionHides))
	TSoftObjectPtr<USoundBase> SoundCue;

	/** Chromatic aberration intensity (0-5 range). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|ChromaticAberration", meta = (ClampMin = "0.0", ClampMax = "5.0", EditCondition = "EffectType == EUWFeedbackType::ChromaticAberration", EditConditionHides))
	float ChromaticAberrationIntensity = 1.0f;

	/** How long the chromatic aberration persists in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|ChromaticAberration", meta = (ClampMin = "0.0", EditCondition = "EffectType == EUWFeedbackType::ChromaticAberration", EditConditionHides))
	float ChromaticAberrationDuration = 0.2f;

	/** FOV punch amount in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|FOVPunch", meta = (EditCondition = "EffectType == EUWFeedbackType::FOVPunch", EditConditionHides))
	float FOVPunchAmount = 5.0f;

	/** How long the FOV punch lasts in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|FOVPunch", meta = (ClampMin = "0.0", EditCondition = "EffectType == EUWFeedbackType::FOVPunch", EditConditionHides))
	float FOVPunchDuration = 0.15f;

	/** Gamepad rumble intensity (0-1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|Rumble", meta = (ClampMin = "0.0", ClampMax = "1.0", EditCondition = "EffectType == EUWFeedbackType::Rumble", EditConditionHides))
	float RumbleIntensity = 0.5f;

	/** Duration of gamepad rumble in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|Rumble", meta = (ClampMin = "0.0", EditCondition = "EffectType == EUWFeedbackType::Rumble", EditConditionHides))
	float RumbleDuration = 0.2f;
};

// ============================================================================
// Rule — maps a gameplay event tag to a set of feedback effects
// ============================================================================

/**
 * FUWFeedbackRule — associates a gameplay event tag with feedback effects.
 * Rules are evaluated when TriggerFeedback is called with a matching tag.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWFeedbackRule
{
	GENERATED_BODY()

	/** The gameplay event tag that triggers this rule (e.g. UW.Event.Kill). Supports hierarchical matching. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|Rule")
	FGameplayTag TriggerTag;

	/** Effects to apply when this rule fires. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|Rule")
	TArray<FUWFeedbackEffect> Effects;

	/** Apply effects to the instigator (the actor that caused the event). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|Rule")
	bool bAffectInstigator = true;

	/** Apply effects to the target (the actor that received the event). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|Rule")
	bool bAffectTarget = false;

	/** Apply effects to all players in the world. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|Rule")
	bool bAffectAll = false;

	/** Minimum time between consecutive triggers of this rule (seconds). 0 = no cooldown. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Feedback|Rule", meta = (ClampMin = "0.0"))
	float Cooldown = 0.0f;
};
