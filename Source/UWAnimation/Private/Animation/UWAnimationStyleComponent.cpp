// Copyright NALWorlds Team. All Rights Reserved.

#include "Animation/UWAnimationStyleComponent.h"
#include "Animation/UWAnimationStyleData.h"
#include "Animation/UWAnimationTags.h"
#include "AI/UWPersonalityComponent.h"
#include "AI/UWEmotionComponent.h"
#include "AI/UWAITags.h"
#include "UWAnimationModule.h"

UUWAnimationStyleComponent::UUWAnimationStyleComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.0f; // Blend every frame, evaluate on interval
	SetIsReplicatedByDefault(false);
}

void UUWAnimationStyleComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	PersonalityComp = Owner->FindComponentByClass<UUWPersonalityComponent>();
	EmotionComp = Owner->FindComponentByClass<UUWEmotionComponent>();

	// Initial evaluation
	if (PersonalityComp)
	{
		EvaluateStyleRules();
		CurrentStyle = TargetStyle;
	}
}

void UUWAnimationStyleComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bHasStyleOverride)
	{
		// Re-evaluate on interval
		TimeSinceLastEvaluation += DeltaTime;
		if (TimeSinceLastEvaluation >= EvaluationInterval)
		{
			EvaluateStyleRules();
			TimeSinceLastEvaluation = 0.0f;
		}
	}

	// Always blend toward target
	BlendStyleParams(DeltaTime);
}

void UUWAnimationStyleComponent::ForceEvaluateStyle()
{
	EvaluateStyleRules();
	TimeSinceLastEvaluation = 0.0f;
}

TArray<float> UUWAnimationStyleComponent::GetMLConditioningVector() const
{
	return CurrentStyle.ToConditioningVector();
}

void UUWAnimationStyleComponent::SetStyleOverride(const FUWAnimationStyleParams& OverrideParams)
{
	bHasStyleOverride = true;
	StyleOverrideParams = OverrideParams;
	TargetStyle = OverrideParams;
}

void UUWAnimationStyleComponent::ClearStyleOverride()
{
	bHasStyleOverride = false;
	EvaluateStyleRules();
}

void UUWAnimationStyleComponent::EvaluateStyleRules()
{
	if (bHasStyleOverride)
	{
		return;
	}

	// Start with personality-derived base style
	FUWAnimationStyleParams BestParams = ComputePersonalityBaseStyle();
	int32 BestPriority = -1;

	// Evaluate data asset rules
	if (StyleData)
	{
		if (!StyleData->bUsePersonalityAutoMapping)
		{
			BestParams = StyleData->DefaultStyle;
		}

		for (const FUWAnimationStyleRule& Rule : StyleData->StyleRules)
		{
			if (Rule.Priority <= BestPriority)
			{
				continue;
			}

			bool bConditionsMet = true;

			// Check personality condition
			if (Rule.PersonalitySpectrum.IsValid() && PersonalityComp)
			{
				const float Value = PersonalityComp->Profile.GetSpectrum(Rule.PersonalitySpectrum);
				if (Value < Rule.MinSpectrumValue || Value > Rule.MaxSpectrumValue)
				{
					bConditionsMet = false;
				}
			}

			// Check emotion condition
			if (bConditionsMet && Rule.EmotionTag.IsValid() && EmotionComp)
			{
				const float Intensity = EmotionComp->GetEmotionIntensity(Rule.EmotionTag);
				if (Intensity < Rule.MinEmotionIntensity)
				{
					bConditionsMet = false;
				}
			}

			if (bConditionsMet)
			{
				BestParams = Rule.Params;
				BestPriority = Rule.Priority;
			}
		}
	}

	const FGameplayTag OldTag = TargetStyle.ActiveStyleTag;
	TargetStyle = BestParams;

	if (OldTag != TargetStyle.ActiveStyleTag)
	{
		OnStyleChanged.Broadcast(OldTag, TargetStyle.ActiveStyleTag);
		UE_LOG(LogUWAnimation, Verbose, TEXT("%s: Style changed %s -> %s"),
			*GetOwner()->GetName(),
			*OldTag.ToString(),
			*TargetStyle.ActiveStyleTag.ToString());
	}
}

void UUWAnimationStyleComponent::BlendStyleParams(float DeltaTime)
{
	if (StyleBlendSpeed <= 0.0f)
	{
		CurrentStyle = TargetStyle;
		return;
	}

	const float Alpha = FMath::Clamp(StyleBlendSpeed * DeltaTime, 0.0f, 1.0f);
	CurrentStyle.Energy       = FMath::Lerp(CurrentStyle.Energy,       TargetStyle.Energy,       Alpha);
	CurrentStyle.Openness     = FMath::Lerp(CurrentStyle.Openness,     TargetStyle.Openness,     Alpha);
	CurrentStyle.Tension      = FMath::Lerp(CurrentStyle.Tension,      TargetStyle.Tension,      Alpha);
	CurrentStyle.Irregularity = FMath::Lerp(CurrentStyle.Irregularity, TargetStyle.Irregularity, Alpha);
	CurrentStyle.Weight       = FMath::Lerp(CurrentStyle.Weight,       TargetStyle.Weight,       Alpha);
	CurrentStyle.ActiveStyleTag = TargetStyle.ActiveStyleTag;
}

FUWAnimationStyleParams UUWAnimationStyleComponent::ComputePersonalityBaseStyle() const
{
	FUWAnimationStyleParams Result;
	Result.ActiveStyleTag = UWTags::Anim_Style_Neutral;

	if (!PersonalityComp)
	{
		return Result;
	}

	const FUWPersonalityProfile& P = PersonalityComp->Profile;

	// --- Energy: driven by Assertiveness, RiskTolerance, and emotion ---
	// High assertiveness + risk tolerance → high energy
	Result.Energy = FMath::Clamp(
		(P.Assertiveness * 0.4f + P.RiskTolerance * 0.3f + P.Optimism * 0.3f),
		0.0f, 1.0f
	);

	// --- Openness: driven by Warmth, Trust, Optimism ---
	// Open body language = warm, trusting, optimistic
	Result.Openness = FMath::Clamp(
		(P.Warmth * 0.35f + P.Trust * 0.35f + P.Optimism * 0.3f),
		0.0f, 1.0f
	);

	// --- Tension: inverse of Stability, boosted by low Trust ---
	// Low stability + low trust → tense movement
	Result.Tension = FMath::Clamp(
		((1.0f - P.Stability) * 0.5f + (1.0f - P.Trust) * 0.3f + P.Sensitivity * 0.2f),
		0.0f, 1.0f
	);

	// --- Irregularity: low Discipline, high Sensitivity ---
	// Impulsive, sensitive characters have more irregular movement
	Result.Irregularity = FMath::Clamp(
		((1.0f - P.Discipline) * 0.5f + P.Sensitivity * 0.3f + P.RiskTolerance * 0.2f),
		0.0f, 1.0f
	);

	// --- Weight: inverse of RiskTolerance, boosted by Discipline ---
	// Cautious, disciplined characters move with more weight/groundedness
	Result.Weight = FMath::Clamp(
		(P.Discipline * 0.4f + (1.0f - P.RiskTolerance) * 0.3f + P.Assertiveness * 0.3f),
		0.0f, 1.0f
	);

	// Apply emotion modifiers if available
	if (EmotionComp)
	{
		const float Fear = EmotionComp->GetEmotionIntensity(UWTags::AI_Emotion_Fear);
		const float Joy = EmotionComp->GetEmotionIntensity(UWTags::AI_Emotion_Joy);
		const float Anger = EmotionComp->GetEmotionIntensity(UWTags::AI_Emotion_Anger);
		const float Sadness = EmotionComp->GetEmotionIntensity(UWTags::AI_Emotion_Sadness);

		// Fear: increase tension, decrease openness
		Result.Tension = FMath::Clamp(Result.Tension + Fear * 0.4f, 0.0f, 1.0f);
		Result.Openness = FMath::Clamp(Result.Openness - Fear * 0.3f, 0.0f, 1.0f);
		Result.Irregularity = FMath::Clamp(Result.Irregularity + Fear * 0.3f, 0.0f, 1.0f);

		// Joy: increase energy, increase openness
		Result.Energy = FMath::Clamp(Result.Energy + Joy * 0.3f, 0.0f, 1.0f);
		Result.Openness = FMath::Clamp(Result.Openness + Joy * 0.3f, 0.0f, 1.0f);

		// Anger: increase energy, increase tension, increase weight
		Result.Energy = FMath::Clamp(Result.Energy + Anger * 0.3f, 0.0f, 1.0f);
		Result.Tension = FMath::Clamp(Result.Tension + Anger * 0.3f, 0.0f, 1.0f);
		Result.Weight = FMath::Clamp(Result.Weight + Anger * 0.2f, 0.0f, 1.0f);

		// Sadness: decrease energy, decrease openness, increase weight
		Result.Energy = FMath::Clamp(Result.Energy - Sadness * 0.4f, 0.0f, 1.0f);
		Result.Openness = FMath::Clamp(Result.Openness - Sadness * 0.3f, 0.0f, 1.0f);
		Result.Weight = FMath::Clamp(Result.Weight + Sadness * 0.2f, 0.0f, 1.0f);
	}

	// Determine dominant style tag from params
	if (Result.Tension > 0.7f && Result.Openness < 0.3f)
	{
		Result.ActiveStyleTag = (Result.Energy > 0.5f)
			? UWTags::Anim_Style_Aggressive
			: UWTags::Anim_Style_Fearful;
	}
	else if (Result.Energy > 0.7f && Result.Openness > 0.6f)
	{
		Result.ActiveStyleTag = UWTags::Anim_Style_Happy;
	}
	else if (Result.Energy < 0.3f && Result.Openness < 0.4f)
	{
		Result.ActiveStyleTag = UWTags::Anim_Style_Sad;
	}
	else if (Result.Energy > 0.6f && Result.Weight > 0.6f && Result.Irregularity < 0.3f)
	{
		Result.ActiveStyleTag = UWTags::Anim_Style_Military;
	}
	else if (Result.Tension < 0.3f && Result.Irregularity > 0.5f)
	{
		Result.ActiveStyleTag = UWTags::Anim_Style_Drunk;
	}
	else if (Result.Energy > 0.5f && Result.Openness > 0.5f && Result.Weight > 0.5f)
	{
		Result.ActiveStyleTag = UWTags::Anim_Style_Confident;
	}
	else if (Result.Tension > 0.5f && Result.Energy > 0.4f && Result.Irregularity > 0.4f)
	{
		Result.ActiveStyleTag = UWTags::Anim_Style_Nervous;
	}
	else if (Result.Tension < 0.4f && Result.Openness < 0.4f && Result.Energy < 0.4f)
	{
		Result.ActiveStyleTag = UWTags::Anim_Style_Sneaky;
	}

	return Result;
}
