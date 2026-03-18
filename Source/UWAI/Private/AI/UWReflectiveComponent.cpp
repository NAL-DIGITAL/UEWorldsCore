// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWReflectiveComponent.h"
#include "AI/UWPersonalityComponent.h"
#include "AI/UWEpisodicMemoryComponent.h"
#include "AI/UWAITags.h"
#include "UWAI.h"

UUWReflectiveComponent::UUWReflectiveComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 10.0f; // Check timer at low frequency
}

void UUWReflectiveComponent::Reflect()
{
	AnalyzeAndDrift();
}

void UUWReflectiveComponent::AnalyzeAndDrift()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	UUWPersonalityComponent* Personality = Owner->FindComponentByClass<UUWPersonalityComponent>();
	const UUWEpisodicMemoryComponent* Episodic = Owner->FindComponentByClass<UUWEpisodicMemoryComponent>();
	if (!Personality || !Episodic)
	{
		return;
	}

	// Count recent episode types
	const TArray<FUWEpisode> Recent = Episodic->GetRecentEpisodes(50);
	if (Recent.Num() == 0)
	{
		return;
	}

	int32 CombatCount = 0;
	int32 SocialCount = 0;
	int32 BetrayalCount = 0;
	float TotalImpact = 0.0f;

	for (const FUWEpisode& Ep : Recent)
	{
		if (Ep.EventTag.MatchesTag(UWTags::AI_Stimulus_Damage))
		{
			CombatCount++;
		}
		if (Ep.EventTag.MatchesTag(UWTags::AI_Stimulus_Social))
		{
			SocialCount++;
		}
		if (Ep.EventTag.MatchesTag(UWTags::AI_Memory_Betrayal))
		{
			BetrayalCount++;
		}
		TotalImpact += Ep.EmotionalImpact;
	}

	const float Total = static_cast<float>(Recent.Num());
	const float CombatRatio = CombatCount / Total;
	const float SocialRatio = SocialCount / Total;

	FUWPersonalityProfile& P = Personality->Profile;
	const float Drift = MaxDriftPerCycle;

	auto ApplyDrift = [this, Drift](float& Value, float Direction, const FNativeGameplayTag& Tag) {
		const float Delta = FMath::Clamp(Direction * Drift, -Drift, Drift);
		Value = FMath::Clamp(Value + Delta, 0.0f, 1.0f);
		if (FMath::Abs(Delta) > KINDA_SMALL_NUMBER)
		{
			OnPersonalityDrifted.Broadcast(Tag, Value);
		}
	};

	// Combat-heavy → battle-hardened
	if (CombatRatio > 0.3f)
	{
		ApplyDrift(P.RiskTolerance, +1.0f, UWTags::AI_Spectrum_RiskTolerance);
		ApplyDrift(P.Stability, +1.0f, UWTags::AI_Spectrum_Stability);
	}

	// Social-heavy → more open
	if (SocialRatio > 0.3f)
	{
		ApplyDrift(P.Warmth, +1.0f, UWTags::AI_Spectrum_Warmth);
		ApplyDrift(P.Trust, +0.5f, UWTags::AI_Spectrum_Trust);
	}

	// Betrayal → trust erosion
	if (BetrayalCount > 0)
	{
		ApplyDrift(P.Trust, -1.0f, UWTags::AI_Spectrum_Trust);
	}

	// High emotional impact → sensitivity increases
	const float AvgImpact = TotalImpact / Total;
	if (AvgImpact > 0.6f)
	{
		ApplyDrift(P.Sensitivity, +0.5f, UWTags::AI_Spectrum_Sensitivity);
	}

	UE_LOG(LogUWAI, Log, TEXT("ReflectiveComponent [%s]: Analyzed %d episodes (combat=%.0f%%, social=%.0f%%, betrayals=%d)"),
		*Owner->GetName(), Recent.Num(), CombatRatio * 100, SocialRatio * 100, BetrayalCount);
}

void UUWReflectiveComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AnalysisTimer += DeltaTime;
	if (AnalysisTimer >= AnalysisInterval)
	{
		AnalysisTimer = 0.0f;
		AnalyzeAndDrift();
	}
}
