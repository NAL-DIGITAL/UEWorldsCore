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

	// Personality modulation. An NPC with no personality component modulates by an
	// all-neutral profile, which the curve maps to 1.0 on every axis — the same
	// behaviour as before, now expressed once instead of as a separate branch.
	FUWPersonalityProfile Profile;
	if (const UUWPersonalityComponent* Personality = GetOwner()->FindComponentByClass<UUWPersonalityComponent>())
	{
		Profile = Personality->Profile;
	}

	FUWOpinion RawDelta;
	RawDelta.Trust     = Rule->TrustDelta;
	RawDelta.Respect   = Rule->RespectDelta;
	RawDelta.Fear      = Rule->FearDelta;
	RawDelta.Affection = Rule->AffectionDelta;
	RawDelta.Rivalry   = Rule->RivalryDelta;

	const FUWOpinion Modulated = ModulateOpinionDelta(Profile, RawDelta);

	Opinion.Trust     = FMath::Clamp(Opinion.Trust     + Modulated.Trust,     0.0f, 1.0f);
	Opinion.Respect   = FMath::Clamp(Opinion.Respect   + Modulated.Respect,   0.0f, 1.0f);
	Opinion.Fear      = FMath::Clamp(Opinion.Fear      + Modulated.Fear,      0.0f, 1.0f);
	Opinion.Affection = FMath::Clamp(Opinion.Affection + Modulated.Affection, 0.0f, 1.0f);
	Opinion.Rivalry   = FMath::Clamp(Opinion.Rivalry   + Modulated.Rivalry,   0.0f, 1.0f);

	OnOpinionChanged.Broadcast(Target, EventTag, Opinion);

	UE_LOG(LogUWAI, Verbose, TEXT("OpinionComponent [%s]: Opinion about %s updated via %s → T=%.2f R=%.2f F=%.2f A=%.2f Ri=%.2f"),
		*GetOwner()->GetName(), *Target->GetName(), *EventTag.ToString(),
		Opinion.Trust, Opinion.Respect, Opinion.Fear, Opinion.Affection, Opinion.Rivalry);
}

FUWOpinion UUWOpinionComponent::ModulateOpinionDelta(const FUWPersonalityProfile& Profile, const FUWOpinion& RawDelta)
{
	FUWOpinion Out;

	// Trust spectrum amplifies trust changes (0.7x at suspicious, 1.3x at trusting)
	Out.Trust     = RawDelta.Trust     * FMath::Lerp(0.7f, 1.3f, Profile.Trust);
	// Warmth amplifies affection changes
	Out.Affection = RawDelta.Affection * FMath::Lerp(0.7f, 1.3f, Profile.Warmth);
	// Sensitivity amplifies fear changes
	Out.Fear      = RawDelta.Fear      * FMath::Lerp(0.7f, 1.3f, Profile.Sensitivity);
	// Assertiveness amplifies respect changes (confident NPCs give/withdraw respect more)
	Out.Respect   = RawDelta.Respect   * FMath::Lerp(0.8f, 1.2f, Profile.Assertiveness);
	// Morality amplifies rivalry changes (moral NPCs feel betrayal more)
	Out.Rivalry   = RawDelta.Rivalry   * FMath::Lerp(0.8f, 1.2f, 1.0f - Profile.Morality);

	return Out;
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
