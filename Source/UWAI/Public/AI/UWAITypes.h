// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWAITypes.generated.h"

/**
 * FUWAIStimulus - Data for a single perception event delivered to an NPC.
 * Created by UWAISubsystem::BroadcastStimulus, consumed by UWAIPerceptionComponent.
 */
USTRUCT(BlueprintType)
struct UWAI_API FUWAIStimulus
{
	GENERATED_BODY()

	/** What kind of stimulus (e.g. UW.AI.Stimulus.Sound, UW.AI.Stimulus.Sight) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI")
	FGameplayTag StimulusType;

	/** Actor that caused the stimulus (attacker, noise source, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI")
	TWeakObjectPtr<AActor> Source;

	/** World location where the stimulus originated */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI")
	FVector Location = FVector::ZeroVector;

	/** Strength of the stimulus (0..1 normalized, higher = more noticeable) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Strength = 1.0f;

	/** World time when this stimulus was created */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI")
	double Timestamp = 0.0;
};

/**
 * FUWAIMemoryEntry - A single piece of NPC knowledge that decays over time.
 * Stored by UWAIMemoryComponent, used for NPC decision-making.
 */
USTRUCT(BlueprintType)
struct UWAI_API FUWAIMemoryEntry
{
	GENERATED_BODY()

	/** The actor this memory is about (may become invalid if actor is destroyed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI")
	TWeakObjectPtr<AActor> Subject;

	/** Tag describing what is remembered (e.g. UW.AI.Memory.LastSeenLocation, UW.AI.Memory.ThreatLevel) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI")
	FGameplayTag InfoTag;

	/** World location associated with this memory (last seen position, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI")
	FVector Location = FVector::ZeroVector;

	/** Numeric value associated with the memory (threat level, interest score, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI")
	float Value = 0.0f;

	/** World time when the memory was created or last refreshed */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI")
	double Timestamp = 0.0;

	/** How long (seconds) before this memory fully decays and is removed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "0.0"))
	float Lifetime = 30.0f;

	/** Current strength (1.0 = fresh, decays toward 0.0 over Lifetime) */
	float GetCurrentStrength(double CurrentTime) const
	{
		if (Lifetime <= 0.0f) return 1.0f;
		const double Age = CurrentTime - Timestamp;
		return FMath::Clamp(1.0f - static_cast<float>(Age / Lifetime), 0.0f, 1.0f);
	}

	bool IsExpired(double CurrentTime) const
	{
		return GetCurrentStrength(CurrentTime) <= 0.0f;
	}
};

/**
 * FUWAIPerceivedActor - An actor currently within the perception component's awareness.
 * Tracks when it was first/last perceived and via which senses.
 */
USTRUCT(BlueprintType)
struct UWAI_API FUWAIPerceivedActor
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "UW|AI")
	TWeakObjectPtr<AActor> Actor;

	/** All stimulus types that detected this actor */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI")
	FGameplayTagContainer ActiveSenses;

	/** Strongest stimulus strength from any sense */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI")
	float MaxStrength = 0.0f;

	/** World time of first perception in current awareness window */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI")
	double FirstPerceivedTime = 0.0;

	/** World time of most recent stimulus from this actor */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI")
	double LastPerceivedTime = 0.0;

	/** Last known location of this actor */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI")
	FVector LastKnownLocation = FVector::ZeroVector;
};
