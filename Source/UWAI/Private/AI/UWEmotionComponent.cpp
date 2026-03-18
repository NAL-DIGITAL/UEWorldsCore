// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWEmotionComponent.h"
#include "AI/UWPersonalityComponent.h"
#include "AI/UWAITags.h"
#include "UWAI.h"

UUWEmotionComponent::UUWEmotionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f; // 4 Hz — emotions don't need per-frame
}

void UUWEmotionComponent::AddEmotion(FGameplayTag EmotionTag, float Intensity, float DecayRate)
{
	if (!EmotionTag.IsValid() || Intensity <= 0.0f)
	{
		return;
	}

	// Personality modulation
	float IntensityMod = 1.0f;
	float DecayMod = 1.0f;

	if (const UUWPersonalityComponent* Personality = GetOwner()->FindComponentByClass<UUWPersonalityComponent>())
	{
		const float StabilityVal = Personality->Profile.Stability;
		const float SensitivityVal = Personality->Profile.Sensitivity;

		// High Sensitivity → stronger intensity (+20% at max)
		IntensityMod = FMath::Lerp(0.9f, 1.2f, SensitivityVal);

		// High Stability → faster decay (emotions don't linger)
		DecayMod = FMath::Lerp(0.7f, 1.5f, StabilityVal);
	}

	const float ModulatedIntensity = FMath::Clamp(Intensity * IntensityMod, 0.0f, 1.0f);
	const float ModulatedDecay = DecayRate * DecayMod;

	// Check if this emotion is already active — if so, intensify
	for (FUWActiveEmotion& Existing : ActiveEmotions)
	{
		if (Existing.EmotionTag == EmotionTag)
		{
			Existing.Intensity = FMath::Clamp(Existing.Intensity + ModulatedIntensity, 0.0f, 1.0f);
			Existing.DecayRate = FMath::Max(Existing.DecayRate, ModulatedDecay);
			return;
		}
	}

	// New emotion — check capacity
	if (ActiveEmotions.Num() >= MaxActiveEmotions)
	{
		// Evict weakest
		int32 WeakestIdx = 0;
		float WeakestIntensity = ActiveEmotions[0].Intensity;
		for (int32 i = 1; i < ActiveEmotions.Num(); ++i)
		{
			if (ActiveEmotions[i].Intensity < WeakestIntensity)
			{
				WeakestIntensity = ActiveEmotions[i].Intensity;
				WeakestIdx = i;
			}
		}
		if (ModulatedIntensity > WeakestIntensity)
		{
			OnEmotionRemoved.Broadcast(ActiveEmotions[WeakestIdx].EmotionTag);
			ActiveEmotions.RemoveAt(WeakestIdx);
		}
		else
		{
			return; // New emotion too weak to displace any existing
		}
	}

	FUWActiveEmotion NewEmotion;
	NewEmotion.EmotionTag = EmotionTag;
	NewEmotion.Intensity = ModulatedIntensity;
	NewEmotion.DecayRate = ModulatedDecay;
	NewEmotion.StartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	ActiveEmotions.Add(NewEmotion);
	OnEmotionAdded.Broadcast(NewEmotion);
}

FUWActiveEmotion UUWEmotionComponent::GetDominantEmotion() const
{
	FUWActiveEmotion Best;
	for (const FUWActiveEmotion& E : ActiveEmotions)
	{
		if (E.Intensity > Best.Intensity)
		{
			Best = E;
		}
	}
	return Best;
}

float UUWEmotionComponent::GetEmotionIntensity(FGameplayTag EmotionTag) const
{
	for (const FUWActiveEmotion& E : ActiveEmotions)
	{
		if (E.EmotionTag == EmotionTag)
		{
			return E.Intensity;
		}
	}
	return 0.0f;
}

bool UUWEmotionComponent::HasEmotion(FGameplayTag EmotionTag, float MinIntensity) const
{
	return GetEmotionIntensity(EmotionTag) >= MinIntensity;
}

void UUWEmotionComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Decay all emotions, remove expired ones
	for (int32 i = ActiveEmotions.Num() - 1; i >= 0; --i)
	{
		ActiveEmotions[i].Intensity -= ActiveEmotions[i].DecayRate * DeltaTime;
		if (ActiveEmotions[i].Intensity <= 0.0f)
		{
			OnEmotionRemoved.Broadcast(ActiveEmotions[i].EmotionTag);
			ActiveEmotions.RemoveAt(i);
		}
	}
}
