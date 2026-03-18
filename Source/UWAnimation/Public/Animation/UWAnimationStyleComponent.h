// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Animation/UWAnimationTypes.h"
#include "UWAnimationStyleComponent.generated.h"

class UUWPersonalityComponent;
class UUWEmotionComponent;
class UUWAnimationStyleData;

/**
 * UUWAnimationStyleComponent — maps personality + emotion to animation style.
 *
 * Reads personality spectra and active emotions from the owning character,
 * evaluates style rules, and outputs FUWAnimationStyleParams that drive
 * both Motion Matching (style index) and ML models (conditioning vector).
 *
 * Attach to AUWCharacter or AUWNPCCharacter. Finds personality/emotion
 * components on the same actor automatically.
 *
 * Style evaluation uses a priority-based rule system:
 * 1. Evaluate all rules whose conditions match current personality + emotion state
 * 2. Select highest-priority matching rule
 * 3. Blend towards target params at configured blend speed
 * 4. Expose final params for Motion Matching and ML inference
 *
 * Tier LOD: Update frequency scales with brain tier (Tier 0 = never, Tier 4 = every tick).
 */
UCLASS(ClassGroup = "UW|Animation", meta = (BlueprintSpawnableComponent))
class UWANIMATION_API UUWAnimationStyleComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWAnimationStyleComponent();

	// ===== Configuration =====

	/** Style rules data asset (defines personality → style mappings) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Style")
	TObjectPtr<UUWAnimationStyleData> StyleData;

	/** Blend speed when transitioning between styles (0 = instant) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Style", meta = (ClampMin = 0.0, ClampMax = 20.0))
	float StyleBlendSpeed = 3.0f;

	/** Minimum time between style re-evaluations (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Style", meta = (ClampMin = 0.0))
	float EvaluationInterval = 0.5f;

	// ===== Output =====

	/** Current blended animation style parameters */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Animation|Style")
	FUWAnimationStyleParams CurrentStyle;

	/** Target style parameters (blending toward) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Animation|Style")
	FUWAnimationStyleParams TargetStyle;

	/** Current active animation source type */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Animation|Style")
	EUWAnimationSourceType ActiveSource = EUWAnimationSourceType::MotionMatching;

	// ===== API =====

	/** Force re-evaluate style rules now (bypasses interval timer) */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation|Style")
	void ForceEvaluateStyle();

	/** Get conditioning vector for ML model input */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|Style")
	TArray<float> GetMLConditioningVector() const;

	/** Get current style tag */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|Style")
	FGameplayTag GetCurrentStyleTag() const { return CurrentStyle.ActiveStyleTag; }

	/** Override style manually (e.g., during cutscene or scripted sequence) */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation|Style")
	void SetStyleOverride(const FUWAnimationStyleParams& OverrideParams);

	/** Clear manual style override, return to personality-driven */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation|Style")
	void ClearStyleOverride();

	/** Check if style is manually overridden */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|Style")
	bool IsStyleOverridden() const { return bHasStyleOverride; }

	// ===== Events =====

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAnimStyleChanged, FGameplayTag, OldStyle, FGameplayTag, NewStyle);

	/** Fired when the active style tag changes */
	UPROPERTY(BlueprintAssignable, Category = "UW|Animation|Events")
	FOnAnimStyleChanged OnStyleChanged;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Evaluate personality + emotion and select best matching style rule */
	void EvaluateStyleRules();

	/** Blend CurrentStyle toward TargetStyle */
	void BlendStyleParams(float DeltaTime);

	/** Compute default style from personality spectra (no rules needed) */
	FUWAnimationStyleParams ComputePersonalityBaseStyle() const;

	UPROPERTY()
	TObjectPtr<UUWPersonalityComponent> PersonalityComp;

	UPROPERTY()
	TObjectPtr<UUWEmotionComponent> EmotionComp;

	float TimeSinceLastEvaluation = 0.0f;
	bool bHasStyleOverride = false;
	FUWAnimationStyleParams StyleOverrideParams;
};
