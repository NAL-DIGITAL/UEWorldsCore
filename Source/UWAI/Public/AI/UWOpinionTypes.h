// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWOpinionTypes.generated.h"

/**
 * FUWOpinion — Per-target opinion scores. All 0–1.
 *
 * Five axes capture how an NPC feels about a specific actor:
 *   Trust:     0=distrusts → 1=trusts completely
 *   Respect:   0=contempt  → 1=deep respect
 *   Fear:      0=not afraid → 1=terrified
 *   Affection: 0=dislikes  → 1=loves
 *   Rivalry:   0=no competition → 1=bitter rival
 */
USTRUCT(BlueprintType)
struct UWAI_API FUWOpinion
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Opinion",
		meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Trust = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Opinion",
		meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Respect = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Opinion",
		meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Fear = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Opinion",
		meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Affection = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Opinion",
		meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Rivalry = 0.0f;
};

/**
 * FUWOpinionEvent — A rule that modifies opinion axes when an event occurs.
 * The EventTag matches against memory/stimulus tags to trigger opinion changes.
 */
USTRUCT(BlueprintType)
struct UWAI_API FUWOpinionEvent
{
	GENERATED_BODY()

	/** Event tag that triggers this rule (e.g., AI_Memory_GiftReceived). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Opinion")
	FGameplayTag EventTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Opinion")
	float TrustDelta = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Opinion")
	float RespectDelta = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Opinion")
	float FearDelta = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Opinion")
	float AffectionDelta = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Opinion")
	float RivalryDelta = 0.0f;
};
