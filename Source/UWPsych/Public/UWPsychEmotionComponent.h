// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "UWPsychEmotionComponent.generated.h"

class UAbilitySystemComponent;
class UUWEmotionAttributeSet;

/**
 * One appraisal goal owned by an NPC.  The GAMYGDALA appraisal loop matches
 * incoming events against this list by GoalTag.
 *
 *  - GoalTag    : which UW.Goal.* category (Survive, Wealth, Belonging, ...).
 *  - Utility    : 0..1 — how important the goal is to this character.
 *  - Likelihood : 0..1 — current belief about goal achievement.  AppraiseEvent
 *                 updates this so subsequent appraisals compute the right Δ.
 */
USTRUCT(BlueprintType)
struct UWPSYCH_API FUWGoal
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Goal")
	FGameplayTag GoalTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Goal", meta = (ClampMin = "0", ClampMax = "1"))
	float Utility = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Goal", meta = (ClampMin = "0", ClampMax = "1"))
	float Likelihood = 0.5f;
};

/**
 * GAMYGDALA-style OCC appraisal pipeline.
 *
 *   1. AppraiseEvent  — looks up a goal by tag, computes ΔLikelihood and an
 *                       intensity I = |ΔL| · Utility · |Congruence|, then
 *                       routes that intensity into Plutchik emotion components
 *                       via the OCC derivation rules described in the project
 *                       brief and architecture doc §6.7.
 *
 *   2. InjectEmotion  — direct push for emotional contagion (e.g., a witnessed
 *                       wave of fear).
 *
 *   3. TickComponent  — decays every emotion attribute toward 0 at a
 *                       configurable per-second rate.
 *
 *   4. UW.Event.ReactionFired listener — wires in to the GameplayMessage bus.
 *                       Any FUWReactionMessage broadcast within WitnessRadius
 *                       is auto-appraised against the actor's first matching
 *                       goal (using the goal tag found in ContextTags and
 *                       Magnitude as the signed delta).
 *
 * Emotion state is replicated via the ASC's UUWEmotionAttributeSet.
 * The Goals array is authoritative on the server only — it does not need to
 * replicate (rules-based derivation is deterministic given the inputs that
 * arrive through gameplay events).
 *
 * Naming note: this class is named UUWPsychEmotionComponent (in a matching
 * filename) because UWAI already exports a different UUWEmotionComponent
 * (an active-emotion-list system) for the legacy NPC stack.  UHT requires
 * unique header filenames across the project, so this module's component
 * carries the Psych- prefix.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent, DisplayName = "UW Psych Emotion"))
class UWPSYCH_API UUWPsychEmotionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWPsychEmotionComponent();

	/** Per-actor list of appraisal goals. Server authoritative. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Emotion|Goals")
	TArray<FUWGoal> Goals;

	/**
	 * Per-second linear decay rate of all eight Plutchik attributes.
	 * Default 0.05/sec gives a half-life of roughly 13.86 seconds
	 * (ln 2 / 0.05).  Higher values calm down faster.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Emotion", meta = (ClampMin = "0", ClampMax = "10"))
	float DecayRatePerSec = 0.05f;

	/**
	 * Spatial gating radius (cm) for the automatic UW.Event.ReactionFired
	 * listener.  Reactions whose payload Location is further than this from
	 * the owner are ignored.  Default 1500 cm = 15 m.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Emotion", meta = (ClampMin = "0"))
	float WitnessRadiusCm = 1500.0f;

	/**
	 * GAMYGDALA core.  Match the goal, update its Likelihood, then derive
	 * OCC emotions and write them onto the ASC's UWEmotionAttributeSet.
	 *
	 * @param EventTag       informational only — the gameplay event tag.
	 * @param GoalTag        which goal to update.  If no matching goal is
	 *                       present the call is a no-op.
	 * @param NewLikelihood  belief about goal achievement after the event (0..1).
	 * @param Congruence     -1 (event harms goal) to +1 (event helps goal).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Emotion")
	void AppraiseEvent(FGameplayTag EventTag, FGameplayTag GoalTag, float NewLikelihood, float Congruence);

	/**
	 * Direct emotion injection — used by emotional contagion, cinematic moments,
	 * scripted shock events.  EmotionTag must be one of the eight Plutchik
	 * primaries (UW.Emotion.Joy / Sadness / Anger / Fear / Trust / Disgust /
	 * Surprise / Anticipation).  Intensity is added on top of the current value
	 * and re-clamped to 0..100.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Emotion")
	void InjectEmotion(FGameplayTag EmotionTag, float Intensity);

	/** Read the current Plutchik 8-vector. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Emotion")
	void GetEmotionVector(float& JoyOut, float& SadOut, float& AngerOut, float& FearOut,
	                      float& TrustOut, float& DisgustOut, float& SurpriseOut, float& AnticipationOut) const;

	/** Return the Plutchik tag of the strongest current emotion (ties → Joy). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Emotion")
	FGameplayTag GetDominantEmotion() const;

	/**
	 * Single decay step driven by UUWEmotionDecaySubsystem.
	 *
	 * This replaces the old per-frame TickComponent decay (which burned GAS
	 * replication bandwidth — 8 attributes * NPCs * 60 fps). The subsystem
	 * calls this at 5 Hz when the owner is near a player, 1 Hz otherwise.
	 */
	void DecayStep(float DeltaSeconds);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Apply OCC derivation to write into the ASC's emotion attributes. */
	void ApplyOCC(float DeltaLikelihood, float Utility, float Congruence);

	/** Add Delta to the named Plutchik emotion (clamped 0..100). */
	void ModifyEmotion(FGameplayTag EmotionTag, float Delta);

	/** Linear decay of every emotion toward 0 by DecayRatePerSec * DeltaTime. */
	void DecayAllEmotions(float DeltaTime);

	/** UW.Event.ReactionFired listener callback. */
	void HandleReactionFired(FGameplayTag Channel, const struct FUWReactionMessage& Message);

	/** Resolve the owner's ASC. */
	UAbilitySystemComponent* GetOwnerASC() const;

	/** Resolve the emotion attribute set on the owner's ASC. */
	UUWEmotionAttributeSet* GetAttributeSet() const;

private:
	/** Handle for the UW.Event.ReactionFired GameplayMessage listener. */
	FGameplayMessageListenerHandle ReactionListenerHandle;
};
