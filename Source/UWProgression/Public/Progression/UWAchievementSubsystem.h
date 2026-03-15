// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Progression/UWAchievementTypes.h"
#include "UWAchievementSubsystem.generated.h"

/**
 * UWAchievementSubsystem - Tracks and unlocks achievements for the current world.
 * Achievements are registered from DataAssets, progress is reported via tags.
 */
UCLASS()
class UWPROGRESSION_API UUWAchievementSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// ========== Registration ==========

	/** Register an achievement definition */
	UFUNCTION(BlueprintCallable, Category = "UW|Achievement")
	void RegisterAchievement(const FUWAchievement& Achievement);

	/** Register multiple achievements at once */
	UFUNCTION(BlueprintCallable, Category = "UW|Achievement")
	void RegisterAchievements(const TArray<FUWAchievement>& Achievements);

	// ========== Progress ==========

	/** Report progress toward achievements matching the trigger tag.
	 *  @param TriggerTag - The event tag (e.g. UW.Achievement.Trigger.EnemyKill)
	 *  @param Delta - How much to increment (default 1)
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Achievement")
	void ReportProgress(FGameplayTag TriggerTag, int32 Delta = 1);

	/** Directly set progress for a specific achievement */
	UFUNCTION(BlueprintCallable, Category = "UW|Achievement")
	void SetProgress(FGameplayTag AchievementTag, int32 NewCount);

	/** Force-unlock an achievement (ignores progress) */
	UFUNCTION(BlueprintCallable, Category = "UW|Achievement")
	void UnlockAchievement(FGameplayTag AchievementTag);

	/** Reset progress for an achievement */
	UFUNCTION(BlueprintCallable, Category = "UW|Achievement")
	void ResetProgress(FGameplayTag AchievementTag);

	/** Reset all achievement progress */
	UFUNCTION(BlueprintCallable, Category = "UW|Achievement")
	void ResetAll();

	// ========== Queries ==========

	/** Get progress for a specific achievement */
	UFUNCTION(BlueprintCallable, Category = "UW|Achievement")
	FUWAchievementProgress GetProgress(FGameplayTag AchievementTag) const;

	/** Get all achievement progress entries */
	UFUNCTION(BlueprintCallable, Category = "UW|Achievement")
	TArray<FUWAchievementProgress> GetAllProgress() const;

	/** Get all registered achievement definitions */
	UFUNCTION(BlueprintCallable, Category = "UW|Achievement")
	TArray<FUWAchievement> GetAllAchievements() const;

	/** Get completion percentage (0..1) */
	UFUNCTION(BlueprintPure, Category = "UW|Achievement")
	float GetCompletionPercent() const;

	/** Get total achievement points earned */
	UFUNCTION(BlueprintPure, Category = "UW|Achievement")
	int32 GetTotalPoints() const;

	/** Is a specific achievement completed? */
	UFUNCTION(BlueprintPure, Category = "UW|Achievement")
	bool IsCompleted(FGameplayTag AchievementTag) const;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|Achievement")
	FUWAchievementUnlockedDelegate OnAchievementUnlocked;

	UPROPERTY(BlueprintAssignable, Category = "UW|Achievement")
	FUWAchievementProgressDelegate OnAchievementProgress;

private:
	/** Achievement definitions keyed by tag */
	TMap<FGameplayTag, FUWAchievement> Definitions;

	/** Runtime progress keyed by achievement tag */
	TMap<FGameplayTag, FUWAchievementProgress> ProgressMap;

	/** Reverse map: trigger tag → achievement tags (many achievements can share a trigger) */
	TMultiMap<FGameplayTag, FGameplayTag> TriggerToAchievementMap;

	/** Internal: check and apply completion */
	void CheckCompletion(FGameplayTag AchievementTag);
};
