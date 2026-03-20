// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWTacticalComponent.generated.h"

/**
 * FUWActionPersonalityRule — Maps an action tag to a personality spectrum modifier.
 *
 * When scoring an action, matching rules apply:
 *   modifier = lerp(1-Weight, 1+Weight, spectrumValue)
 * If bInvert is true, uses (1 - spectrumValue) instead.
 */
USTRUCT(BlueprintType)
struct UWAI_API FUWActionPersonalityRule
{
	GENERATED_BODY()

	/** Action tag to match (uses MatchesTag for hierarchy). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Tactical")
	FGameplayTag ActionTag;

	/** Which personality spectrum modulates this action. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Tactical")
	FGameplayTag SpectrumTag;

	/** How strongly this spectrum affects the score (0–1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Tactical",
		meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Weight = 0.3f;

	/** If true, use (1 - spectrum) instead of spectrum. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Tactical")
	bool bInvert = false;
};

/** Weights for position scoring against influence map layers. */
USTRUCT(BlueprintType)
struct UWAI_API FUWPositionScoringWeights
{
	GENERATED_BODY()

	/** Threat influence weight (negative = avoid threat). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Tactical")
	float ThreatWeight = -1.0f;

	/** Cover influence weight (positive = prefer cover). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Tactical")
	float CoverWeight = 1.0f;

	/** Ally proximity weight (moderate = team cohesion). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Tactical")
	float AllyWeight = 0.3f;

	/** Directness weight (positive = advance toward goal). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Tactical")
	float DirectnessWeight = 0.2f;
};

/**
 * UUWTacticalComponent — Utility scoring with personality modulation.
 *
 * Takes a base action score and multiplies it by personality-derived modifiers.
 * Rules are loaded from default set + brain module DataAssets.
 *
 * Example: Combat.Attack scored at 0.8 base, with rules:
 *   Assertiveness(+0.3, not inverted) at 0.9 → modifier = lerp(0.7, 1.3, 0.9) = 1.24
 *   RiskTolerance(+0.2, not inverted) at 0.7 → modifier = lerp(0.8, 1.2, 0.7) = 1.08
 *   Final: 0.8 * 1.24 * 1.08 = 1.07
 */
UCLASS(ClassGroup = (AI), meta = (BlueprintSpawnableComponent))
class UWAI_API UUWTacticalComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWTacticalComponent();

	/** Score an action tag, applying personality modulation to the base score. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Tactical")
	float ScoreAction(FGameplayTag ActionTag, float BaseScore) const;

	/** Evaluate multiple candidate actions and return the best-scoring tag. */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Tactical")
	FGameplayTag EvaluateBestAction(const TArray<FGameplayTag>& CandidateActions,
		const TArray<float>& BaseScores) const;

	/** Evaluate candidate positions using influence maps and return best-scoring position.
	 *  Directness = (dist(NPC,Goal) - dist(Pos,Goal)) / dist(NPC,Pos).
	 *  Requires UUWInfluenceMapSubsystem to be active. */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Tactical")
	FVector EvaluateBestPosition(
		const TArray<FVector>& CandidatePositions,
		const FVector& GoalPosition,
		const FUWPositionScoringWeights& Weights) const;

	/** Personality modifier rules. Loaded from defaults + brain modules. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Tactical")
	TArray<FUWActionPersonalityRule> ModifierRules;

private:
	void InitializeDefaultRules();
};
