// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AI/UWOpinionTypes.h"
#include "AI/UWPersonalityTypes.h"
#include "UWOpinionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWOpinionChangedDelegate,
	AActor*, Target, FGameplayTag, EventTag, FUWOpinion, NewOpinion);

/**
 * UUWOpinionComponent — Per-target opinion tracking with personality-modulated updates.
 *
 * Stores a Trust/Respect/Fear/Affection/Rivalry opinion for each known actor.
 * Opinion events (e.g., gift received, betrayal, combat ally) modify these axes.
 * Personality spectra modulate the magnitude of changes:
 *   - High Trust spectrum → bigger Trust gains
 *   - High Warmth → bigger Affection gains
 *   - High Sensitivity → bigger Fear gains
 *
 * Opinion thresholds drive behavior:
 *   Trust > 0.7 → share info, offer discounts
 *   Trust < 0.3 → refuse trade, misleading directions
 *   Fear > 0.6 → flee from target, obey commands
 *   Respect > 0.7 → follow commands, better quests
 *   Rivalry > 0.5 → competitive behavior, challenges
 */
UCLASS(ClassGroup = (AI), meta = (BlueprintSpawnableComponent))
class UWAI_API UUWOpinionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWOpinionComponent();

	/** Opinion event rules. Populated with defaults, can be overridden per NPC. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Opinion")
	TArray<FUWOpinionEvent> OpinionRules;

	/** Get opinion about a specific actor. Returns neutral if none stored. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Opinion")
	FUWOpinion GetOpinion(AActor* Target) const;

	/** Apply an opinion event toward a target. Personality modulates deltas. */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Opinion")
	void ApplyOpinionEvent(AActor* Target, FGameplayTag EventTag);

	/**
	 * The one definition of how personality scales an opinion delta.
	 *
	 * Pure and actor-free so a caller that has a profile but no component — the UWLife
	 * bridge implements IUWLOpinionModulation with it — modulates through exactly the
	 * same curve instead of keeping a second copy of these constants in step by hand.
	 *
	 * @param Profile   Personality of the actor forming the opinion.
	 * @param RawDelta  Per-axis change before modulation.
	 * @return          The same deltas scaled per axis. No clamping: the caller owns the
	 *                  bounds of whatever it is adding to.
	 */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Opinion")
	static FUWOpinion ModulateOpinionDelta(const FUWPersonalityProfile& Profile, const FUWOpinion& RawDelta);

	/** Directly set opinion for a target (e.g., from graph memory restore). */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Opinion")
	void SetOpinion(AActor* Target, const FUWOpinion& Opinion);

	/** Get the most-trusted known actor. Returns nullptr if no opinions stored. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Opinion")
	AActor* GetMostTrusted() const;

	/** Get the most-feared known actor. Returns nullptr if no opinions stored. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Opinion")
	AActor* GetMostFeared() const;

	/** Get all actors with stored opinions. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Opinion")
	TArray<AActor*> GetKnownActors() const;

	UPROPERTY(BlueprintAssignable, Category = "UW|AI|Opinion")
	FUWOpinionChangedDelegate OnOpinionChanged;

private:
	TMap<TWeakObjectPtr<AActor>, FUWOpinion> Opinions;

	const FUWOpinionEvent* FindRule(const FGameplayTag& EventTag) const;
	void InitializeDefaultRules();
};
