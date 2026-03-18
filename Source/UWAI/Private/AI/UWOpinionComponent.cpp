// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWOpinionComponent.h"
#include "AI/UWPersonalityComponent.h"
#include "AI/UWAITags.h"
#include "UWAI.h"

UUWOpinionComponent::UUWOpinionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	InitializeDefaultRules();
}

void UUWOpinionComponent::InitializeDefaultRules()
{
	// Default opinion event rules from spec.
	// These can be overridden per NPC via data asset.

	auto AddRule = [this](const FNativeGameplayTag& Tag, float T, float R, float Fe, float A, float Ri) {
		FUWOpinionEvent Rule;
		Rule.EventTag = Tag;
		Rule.TrustDelta = T;
		Rule.RespectDelta = R;
		Rule.FearDelta = Fe;
		Rule.AffectionDelta = A;
		Rule.RivalryDelta = Ri;
		OpinionRules.Add(Rule);
	};

	AddRule(UWTags::AI_Memory_GiftReceived, +0.10f, +0.00f, +0.00f, +0.05f, +0.00f);
	AddRule(UWTags::AI_Memory_CombatAlly,   +0.20f, +0.15f, +0.00f, +0.00f, +0.00f);
	AddRule(UWTags::AI_Memory_Betrayal,     -0.50f, +0.00f, +0.00f, +0.00f, +0.30f);
	AddRule(UWTags::AI_Stimulus_Damage,     -0.30f, +0.00f, +0.20f, +0.00f, +0.00f);
	AddRule(UWTags::AI_Stimulus_Social,     +0.05f, +0.00f, +0.00f, +0.00f, +0.00f);
}

FUWOpinion UUWOpinionComponent::GetOpinion(AActor* Target) const
{
	if (!Target)
	{
		return FUWOpinion();
	}

	const TWeakObjectPtr<AActor> WeakTarget(Target);
	if (const FUWOpinion* Found = Opinions.Find(WeakTarget))
	{
		return *Found;
	}
	return FUWOpinion(); // Neutral default
}

void UUWOpinionComponent::ApplyOpinionEvent(AActor* Target, FGameplayTag EventTag)
{
	if (!Target || !EventTag.IsValid())
	{
		return;
	}

	const FUWOpinionEvent* Rule = FindRule(EventTag);
	if (!Rule)
	{
		return;
	}

	// Get or create opinion for target
	const TWeakObjectPtr<AActor> WeakTarget(Target);
	FUWOpinion& Opinion = Opinions.FindOrAdd(WeakTarget);

	// Personality modulation
	float TrustMod = 1.0f;
	float RespectMod = 1.0f;
	float FearMod = 1.0f;
	float AffectionMod = 1.0f;
	float RivalryMod = 1.0f;

	if (const UUWPersonalityComponent* Personality = GetOwner()->FindComponentByClass<UUWPersonalityComponent>())
	{
		// Trust spectrum amplifies trust changes (0.7x at suspicious, 1.3x at trusting)
		TrustMod = FMath::Lerp(0.7f, 1.3f, Personality->Profile.Trust);
		// Warmth amplifies affection changes
		AffectionMod = FMath::Lerp(0.7f, 1.3f, Personality->Profile.Warmth);
		// Sensitivity amplifies fear changes
		FearMod = FMath::Lerp(0.7f, 1.3f, Personality->Profile.Sensitivity);
		// Assertiveness amplifies respect changes (confident NPCs give/withdraw respect more)
		RespectMod = FMath::Lerp(0.8f, 1.2f, Personality->Profile.Assertiveness);
		// Morality amplifies rivalry changes (moral NPCs feel betrayal more)
		RivalryMod = FMath::Lerp(0.8f, 1.2f, 1.0f - Personality->Profile.Morality);
	}

	Opinion.Trust     = FMath::Clamp(Opinion.Trust     + Rule->TrustDelta     * TrustMod,     0.0f, 1.0f);
	Opinion.Respect   = FMath::Clamp(Opinion.Respect   + Rule->RespectDelta   * RespectMod,   0.0f, 1.0f);
	Opinion.Fear      = FMath::Clamp(Opinion.Fear      + Rule->FearDelta      * FearMod,      0.0f, 1.0f);
	Opinion.Affection = FMath::Clamp(Opinion.Affection + Rule->AffectionDelta * AffectionMod, 0.0f, 1.0f);
	Opinion.Rivalry   = FMath::Clamp(Opinion.Rivalry   + Rule->RivalryDelta   * RivalryMod,   0.0f, 1.0f);

	OnOpinionChanged.Broadcast(Target, EventTag, Opinion);

	UE_LOG(LogUWAI, Verbose, TEXT("OpinionComponent [%s]: Opinion about %s updated via %s → T=%.2f R=%.2f F=%.2f A=%.2f Ri=%.2f"),
		*GetOwner()->GetName(), *Target->GetName(), *EventTag.ToString(),
		Opinion.Trust, Opinion.Respect, Opinion.Fear, Opinion.Affection, Opinion.Rivalry);
}

void UUWOpinionComponent::SetOpinion(AActor* Target, const FUWOpinion& Opinion)
{
	if (!Target)
	{
		return;
	}
	Opinions.Add(TWeakObjectPtr<AActor>(Target), Opinion);
}

AActor* UUWOpinionComponent::GetMostTrusted() const
{
	AActor* Best = nullptr;
	float BestTrust = -1.0f;
	for (const auto& Pair : Opinions)
	{
		if (AActor* Actor = Pair.Key.Get())
		{
			if (Pair.Value.Trust > BestTrust)
			{
				BestTrust = Pair.Value.Trust;
				Best = Actor;
			}
		}
	}
	return Best;
}

AActor* UUWOpinionComponent::GetMostFeared() const
{
	AActor* Best = nullptr;
	float BestFear = -1.0f;
	for (const auto& Pair : Opinions)
	{
		if (AActor* Actor = Pair.Key.Get())
		{
			if (Pair.Value.Fear > BestFear)
			{
				BestFear = Pair.Value.Fear;
				Best = Actor;
			}
		}
	}
	return Best;
}

TArray<AActor*> UUWOpinionComponent::GetKnownActors() const
{
	TArray<AActor*> Result;
	for (const auto& Pair : Opinions)
	{
		if (AActor* Actor = Pair.Key.Get())
		{
			Result.Add(Actor);
		}
	}
	return Result;
}

const FUWOpinionEvent* UUWOpinionComponent::FindRule(const FGameplayTag& EventTag) const
{
	for (const FUWOpinionEvent& Rule : OpinionRules)
	{
		if (EventTag.MatchesTag(Rule.EventTag))
		{
			return &Rule;
		}
	}
	return nullptr;
}
