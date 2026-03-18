// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWEmotionComponent.generated.h"

class UUWPersonalityComponent;

/** An active emotion with intensity and decay. */
USTRUCT(BlueprintType)
struct UWAI_API FUWActiveEmotion
{
	GENERATED_BODY()

	/** Emotion type (e.g., UW.AI.Emotion.Fear) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Emotion")
	FGameplayTag EmotionTag;

	/** Current intensity (0–1). Decays over time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Emotion",
		meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Intensity = 0.0f;

	/** Decay rate per second. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Emotion",
		meta = (ClampMin = 0.0))
	float DecayRate = 0.1f;

	/** World time when this emotion was first triggered. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI|Emotion")
	double StartTime = 0.0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWEmotionAddedDelegate, const FUWActiveEmotion&, Emotion);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWEmotionRemovedDelegate, FGameplayTag, EmotionTag);

/**
 * UUWEmotionComponent — Active emotions with intensity and decay.
 *
 * Emotions are triggered by stimuli (damage → Fear/Anger, social → Joy/Trust, etc.)
 * and decay over time. Personality modulates decay rate and intensity gain:
 * - High Stability → faster decay (emotions don't linger)
 * - Low Stability → slower decay (emotions build up)
 * - High Sensitivity → stronger intensity gain
 *
 * Max 8 simultaneous emotions. Adding a duplicate increases its intensity.
 */
UCLASS(ClassGroup = (AI), meta = (BlueprintSpawnableComponent))
class UWAI_API UUWEmotionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWEmotionComponent();

	/** Add or intensify an emotion. Personality modulates the effect. */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Emotion")
	void AddEmotion(FGameplayTag EmotionTag, float Intensity = 0.5f, float DecayRate = 0.1f);

	/** Get the dominant (highest intensity) active emotion. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Emotion")
	FUWActiveEmotion GetDominantEmotion() const;

	/** Get intensity of a specific emotion. Returns 0 if not active. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Emotion")
	float GetEmotionIntensity(FGameplayTag EmotionTag) const;

	/** Check if an emotion is active above a threshold. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Emotion")
	bool HasEmotion(FGameplayTag EmotionTag, float MinIntensity = 0.1f) const;

	/** Get all active emotions. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Emotion")
	const TArray<FUWActiveEmotion>& GetActiveEmotions() const { return ActiveEmotions; }

	UPROPERTY(BlueprintAssignable, Category = "UW|AI|Emotion")
	FUWEmotionAddedDelegate OnEmotionAdded;

	UPROPERTY(BlueprintAssignable, Category = "UW|AI|Emotion")
	FUWEmotionRemovedDelegate OnEmotionRemoved;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	static constexpr int32 MaxActiveEmotions = 8;

	UPROPERTY()
	TArray<FUWActiveEmotion> ActiveEmotions;
};
