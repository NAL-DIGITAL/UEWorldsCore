// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AI/UWAITypes.h"
#include "UWAIMemoryComponent.generated.h"

/**
 * UWAIMemoryComponent - Time-decayed knowledge store for NPC decision-making.
 *
 * Stores tagged memory entries about actors and locations. Each entry has a
 * configurable lifetime and decays linearly. Entries can be refreshed (resetting
 * their timestamp) or overwritten. Used by behavior tree services to persist
 * knowledge across perception cycles (e.g. "I saw Player at location X, 10 seconds ago").
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWAI_API UUWAIMemoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWAIMemoryComponent();

	/** Maximum number of memory entries (oldest/weakest evicted first) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Memory", meta = (ClampMin = "1"))
	int32 MaxEntries = 64;

	/** Default lifetime for new memories if not specified per-entry (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Memory", meta = (ClampMin = "1.0"))
	float DefaultLifetime = 30.0f;

	/**
	 * Store a memory entry. If an entry with the same Subject+InfoTag already
	 * exists, it will be refreshed (timestamp reset, values updated).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Memory")
	void Remember(AActor* Subject, FGameplayTag InfoTag, FVector Location, float Value, float Lifetime = -1.0f);

	/** Retrieve the most recent memory matching Subject+InfoTag. Returns false if not found or expired. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI|Memory")
	bool Recall(AActor* Subject, FGameplayTag InfoTag, FUWAIMemoryEntry& OutEntry) const;

	/** Get all memories about a specific actor (non-expired) */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI|Memory")
	TArray<FUWAIMemoryEntry> RecallAll(AActor* Subject) const;

	/** Get all memories matching a specific info tag (non-expired) */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI|Memory")
	TArray<FUWAIMemoryEntry> RecallByTag(FGameplayTag InfoTag) const;

	/** Forget everything about a specific actor */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Memory")
	void Forget(AActor* Subject);

	/** Forget all memories */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Memory")
	void ForgetAll();

	/** Get the number of active (non-expired) memory entries */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI|Memory")
	int32 GetActiveMemoryCount() const;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	TArray<FUWAIMemoryEntry> Entries;

	/** Find index of existing entry with matching Subject+InfoTag, or INDEX_NONE */
	int32 FindEntryIndex(AActor* Subject, FGameplayTag InfoTag) const;

	/** Remove expired entries and enforce MaxEntries limit */
	void Cleanup();
};
