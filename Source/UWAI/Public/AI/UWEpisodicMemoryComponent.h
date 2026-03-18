// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWEpisodicMemoryComponent.generated.h"

/** A significant event stored in episodic memory. */
USTRUCT(BlueprintType)
struct UWAI_API FUWEpisode
{
	GENERATED_BODY()

	/** What happened (e.g., AI_Stimulus_Damage, AI_Memory_CombatAlly) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Memory")
	FGameplayTag EventTag;

	/** Actors involved in this episode */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI|Memory")
	TArray<TObjectPtr<AActor>> Actors;

	/** Where it happened */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Memory")
	FVector Location = FVector::ZeroVector;

	/** Emotional impact (0–1). Higher = more memorable. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Memory",
		meta = (ClampMin = 0.0, ClampMax = 1.0))
	float EmotionalImpact = 0.0f;

	/** Outcome tag (success/failure/neutral). Optional. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Memory")
	FGameplayTag Outcome;

	/** World time when this episode was recorded. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI|Memory")
	double Timestamp = 0.0;

	/** Lifetime in seconds before eviction. Default 5 min. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Memory",
		meta = (ClampMin = 0.0))
	float Lifetime = 300.0f;

	bool IsExpired(double CurrentTime) const
	{
		return (CurrentTime - Timestamp) >= Lifetime;
	}
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWEpisodeRecordedDelegate, const FUWEpisode&, Episode);

/**
 * UUWEpisodicMemoryComponent — Significant event storage (Layer 2 memory).
 *
 * Promoted from working memory when events pass a "significance check":
 *   - Damage > 10% health
 *   - Social event (opinion change > 0.2)
 *   - Quest-related event
 *   - Death/knockout
 *
 * Max 256 entries, oldest evicted when full.
 * Used by Tier 2-3 for decision context.
 */
UCLASS(ClassGroup = (AI), meta = (BlueprintSpawnableComponent))
class UWAI_API UUWEpisodicMemoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWEpisodicMemoryComponent();

	/** Record a significant episode. */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Memory")
	void RecordEpisode(FGameplayTag EventTag, const TArray<AActor*>& InActors,
		FVector Location, float EmotionalImpact, FGameplayTag Outcome);

	/** Get all non-expired episodes matching a tag. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Memory")
	TArray<FUWEpisode> RecallByTag(FGameplayTag EventTag) const;

	/** Get all non-expired episodes involving a specific actor. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Memory")
	TArray<FUWEpisode> RecallByActor(AActor* Actor) const;

	/** Get the N most recent non-expired episodes. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Memory")
	TArray<FUWEpisode> GetRecentEpisodes(int32 Count = 10) const;

	/** Get the N highest emotional impact non-expired episodes. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Memory")
	TArray<FUWEpisode> GetMostImpactful(int32 Count = 5) const;

	/** Current episode count. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Memory")
	int32 GetEpisodeCount() const { return Episodes.Num(); }

	/** Direct access to all episodes. */
	const TArray<FUWEpisode>& GetAllEpisodes() const { return Episodes; }

	UPROPERTY(BlueprintAssignable, Category = "UW|AI|Memory")
	FUWEpisodeRecordedDelegate OnEpisodeRecorded;

	/** Max stored episodes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Memory",
		meta = (ClampMin = 1))
	int32 MaxEpisodes = 256;

	/** Default episode lifetime in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Memory",
		meta = (ClampMin = 1.0))
	float DefaultLifetime = 300.0f;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	UPROPERTY()
	TArray<FUWEpisode> Episodes;
};
