// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWTacticalComponent.h"
#include "AI/UWPersonalityComponent.h"
#include "AI/UWInfluenceMapSubsystem.h"
#include "AI/UWAITags.h"
#include "UWAI.h"

UUWTacticalComponent::UUWTacticalComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	InitializeDefaultRules();
}

void UUWTacticalComponent::InitializeDefaultRules()
{
	// Default rules from spec section 2 "How Spectra Modulate Decisions"
	// These map action types to personality spectra that amplify/dampen them.

	auto AddRule = [this](const TCHAR* ActionStr, const FNativeGameplayTag& Spectrum, float W, bool Inv) {
		FUWActionPersonalityRule Rule;
		Rule.ActionTag = FGameplayTag::RequestGameplayTag(FName(ActionStr), false);
		Rule.SpectrumTag = Spectrum;
		Rule.Weight = W;
		Rule.bInvert = Inv;
		if (Rule.ActionTag.IsValid())
		{
			ModifierRules.Add(Rule);
		}
	};

	// Combat actions
	AddRule(TEXT("UW.Action.Combat.Attack"),  UWTags::AI_Spectrum_Assertiveness, 0.3f, false);
	AddRule(TEXT("UW.Action.Combat.Attack"),  UWTags::AI_Spectrum_RiskTolerance, 0.2f, false);
	AddRule(TEXT("UW.Action.Combat.Flee"),    UWTags::AI_Spectrum_RiskTolerance, 0.5f, true);  // Cautious NPCs flee more
	AddRule(TEXT("UW.Action.Combat.Flee"),    UWTags::AI_Spectrum_Stability,     0.2f, true);  // Volatile NPCs flee more

	// Social actions
	AddRule(TEXT("UW.Action.Social.TalkTo"),    UWTags::AI_Spectrum_Warmth, 0.4f, false);
	AddRule(TEXT("UW.Action.Social.TalkTo"),    UWTags::AI_Spectrum_Trust,  0.1f, false);
	AddRule(TEXT("UW.Action.Social.TradeWith"), UWTags::AI_Spectrum_Trust,  0.2f, false);
	AddRule(TEXT("UW.Action.Social.TradeWith"), UWTags::AI_Spectrum_Morality, 0.1f, true);  // Immoral NPCs trade more freely

	// Strategy-level
	AddRule(TEXT("UW.Strategy.Aggressive"),  UWTags::AI_Spectrum_Assertiveness, 0.4f, false);
	AddRule(TEXT("UW.Strategy.Aggressive"),  UWTags::AI_Spectrum_RiskTolerance, 0.3f, false);
	AddRule(TEXT("UW.Strategy.Diplomatic"),  UWTags::AI_Spectrum_Warmth,        0.3f, false);
	AddRule(TEXT("UW.Strategy.Diplomatic"),  UWTags::AI_Spectrum_Discipline,    0.2f, false);
}

float UUWTacticalComponent::ScoreAction(FGameplayTag ActionTag, float BaseScore) const
{
	if (!ActionTag.IsValid())
	{
		return BaseScore;
	}

	const UUWPersonalityComponent* Personality = GetOwner()
		? GetOwner()->FindComponentByClass<UUWPersonalityComponent>()
		: nullptr;

	if (!Personality)
	{
		return BaseScore;
	}

	float Modifier = 1.0f;
	for (const FUWActionPersonalityRule& Rule : ModifierRules)
	{
		if (!ActionTag.MatchesTag(Rule.ActionTag))
		{
			continue;
		}

		float SpectrumVal = Personality->GetSpectrum(Rule.SpectrumTag);
		if (Rule.bInvert)
		{
			SpectrumVal = 1.0f - SpectrumVal;
		}

		// Modifier: center at 1.0, range [1-Weight .. 1+Weight]
		Modifier *= FMath::Lerp(1.0f - Rule.Weight, 1.0f + Rule.Weight, SpectrumVal);
	}

	return BaseScore * Modifier;
}

FGameplayTag UUWTacticalComponent::EvaluateBestAction(const TArray<FGameplayTag>& CandidateActions,
	const TArray<float>& BaseScores) const
{
	if (CandidateActions.Num() == 0 || CandidateActions.Num() != BaseScores.Num())
	{
		return FGameplayTag();
	}

	int32 BestIdx = 0;
	float BestScore = ScoreAction(CandidateActions[0], BaseScores[0]);

	for (int32 i = 1; i < CandidateActions.Num(); ++i)
	{
		const float Score = ScoreAction(CandidateActions[i], BaseScores[i]);
		if (Score > BestScore)
		{
			BestScore = Score;
			BestIdx = i;
		}
	}

	return CandidateActions[BestIdx];
}

FVector UUWTacticalComponent::EvaluateBestPosition(
	const TArray<FVector>& CandidatePositions,
	const FVector& GoalPosition,
	const FUWPositionScoringWeights& Weights) const
{
	if (CandidatePositions.IsEmpty())
	{
		return GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
	}

	const UUWInfluenceMapSubsystem* InfluenceMap = nullptr;
	if (const UWorld* World = GetWorld())
	{
		InfluenceMap = World->GetSubsystem<UUWInfluenceMapSubsystem>();
	}

	const FVector NPCLocation = GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
	const float DistToGoal = FVector::Dist(NPCLocation, GoalPosition);

	FVector BestPosition = CandidatePositions[0];
	float BestScore = -BIG_NUMBER;

	for (const FVector& Pos : CandidatePositions)
	{
		float Score = 0.f;

		if (InfluenceMap)
		{
			Score += Weights.ThreatWeight * InfluenceMap->QueryInfluence(
				UWTags::AI_Influence_Threat, Pos);
			Score += Weights.CoverWeight * InfluenceMap->QueryInfluence(
				UWTags::AI_Influence_Cover, Pos);
			Score += Weights.AllyWeight * InfluenceMap->QueryInfluence(
				UWTags::AI_Influence_Ally, Pos);
		}

		// Directness: how much this position advances toward the goal
		const float DistNPCToPos = FVector::Dist(NPCLocation, Pos);
		if (DistNPCToPos > KINDA_SMALL_NUMBER)
		{
			const float DistPosToGoal = FVector::Dist(Pos, GoalPosition);
			const float Directness = (DistToGoal - DistPosToGoal) / DistNPCToPos;
			Score += Weights.DirectnessWeight * Directness;
		}

		if (Score > BestScore)
		{
			BestScore = Score;
			BestPosition = Pos;
		}
	}

	return BestPosition;
}
