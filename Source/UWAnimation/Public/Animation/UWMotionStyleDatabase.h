// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Animation/UWAnimationTypes.h"
#include "UWMotionStyleDatabase.generated.h"

class UUWAnimationStyleComponent;

// ─────────────────────────────────────────────────────────────
// FUWMotionStyleBlend — weighted database reference for blending
// ─────────────────────────────────────────────────────────────

/**
 * Result struct returned when querying for blend-compatible databases.
 * Contains the PoseSearch database reference, its blend weight
 * (inverse-distance, normalised across the result set), and the
 * originating style tag for debug/UI purposes.
 */
USTRUCT(BlueprintType)
struct UWANIMATION_API FUWMotionStyleBlend
{
	GENERATED_BODY()

	/** PoseSearch database asset to use */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Animation|MotionStyle")
	TSoftObjectPtr<UObject> PoseSearchDatabase;

	/** Normalised blend weight (0..1, all weights in a result set sum to 1) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Animation|MotionStyle")
	float BlendWeight = 0.0f;

	/** Style tag this database is associated with */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Animation|MotionStyle")
	FGameplayTag StyleTag;
};

// ─────────────────────────────────────────────────────────────
// FUWMotionStyleEntry — one slot in the style database
// ─────────────────────────────────────────────────────────────

/**
 * Maps a style tag and its "ideal" style-param centre to a specific
 * UE5 PoseSearch database asset.  The MatchRadius defines how far
 * (in Euclidean distance over the 5-D style-param space) the current
 * style can be from StyleCenter before this entry is considered
 * out-of-range.  Priority breaks ties when multiple entries are
 * within range.
 */
USTRUCT(BlueprintType)
struct UWANIMATION_API FUWMotionStyleEntry
{
	GENERATED_BODY()

	/** Which style this entry represents (e.g., UW.Anim.Style.Confident) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|MotionStyle")
	FGameplayTag StyleTag;

	/** Soft reference to the PoseSearch database asset */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|MotionStyle")
	TSoftObjectPtr<UObject> PoseSearchDatabase;

	/** The "ideal" style parameters for this database */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|MotionStyle")
	FUWAnimationStyleParams StyleCenter;

	/** Maximum Euclidean distance from StyleCenter for this entry to be considered a match */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|MotionStyle", meta = (ClampMin = 0.01, ClampMax = 2.0))
	float MatchRadius = 0.3f;

	/** Higher priority wins when multiple entries are within range */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|MotionStyle")
	int32 Priority = 0;
};

// ─────────────────────────────────────────────────────────────
// UUWMotionStyleDatabase — data asset holding all entries
// ─────────────────────────────────────────────────────────────

/**
 * Data asset that maps animation style parameters to PoseSearch
 * database selections.  At runtime the UUWMotionStyleComponent
 * reads the current FUWAnimationStyleParams from the owning
 * actor's AnimationStyleComponent, queries this asset, and
 * selects the best-matching database (or a blend set).
 *
 * Create one per character archetype or share a single global one.
 */
UCLASS(BlueprintType)
class UWANIMATION_API UUWMotionStyleDatabase : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** All registered style → database mappings */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|MotionStyle")
	TArray<FUWMotionStyleEntry> Entries;

	/** Fallback entry used when no other entry is within range */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|MotionStyle")
	FUWMotionStyleEntry DefaultEntry;

	// ===== Queries =====

	/**
	 * Find the single best PoseSearch database for CurrentStyle.
	 *
	 * Algorithm:
	 *  1. Compute Euclidean distance between CurrentStyle vector and
	 *     each entry's StyleCenter vector.
	 *  2. Discard entries whose distance > MatchRadius.
	 *  3. Among remaining, select highest Priority. Ties broken by
	 *     shortest distance.
	 *  4. If nothing qualifies, return DefaultEntry's database.
	 *
	 * @return Soft-resolved UObject* (a PoseSearch database), or nullptr
	 *         if DefaultEntry also has no database assigned.
	 */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|MotionStyle")
	UObject* FindBestDatabase(const FUWAnimationStyleParams& CurrentStyle) const;

	/**
	 * Find the top N databases for style-blended Motion Matching.
	 *
	 * Returns entries sorted by ascending distance, capped at MaxResults.
	 * Blend weights are computed as inverse distance (normalised so they
	 * sum to 1). An exact match (distance ≈ 0) gets weight 1.0 and all
	 * others are zeroed.
	 *
	 * @param CurrentStyle   Current animation style parameters.
	 * @param MaxResults     Maximum entries to return (default 2).
	 * @return Array of FUWMotionStyleBlend sorted by distance.
	 */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|MotionStyle")
	TArray<FUWMotionStyleBlend> FindBlendDatabases(const FUWAnimationStyleParams& CurrentStyle, int32 MaxResults = 2) const;

private:
	/** Euclidean distance between two style-param vectors (5-D) */
	static float ComputeStyleDistance(const FUWAnimationStyleParams& A, const FUWAnimationStyleParams& B);
};

// ─────────────────────────────────────────────────────────────
// UUWMotionStyleComponent — ticks evaluation, triggers transitions
// ─────────────────────────────────────────────────────────────

/** Delegate broadcast when the active PoseSearch database changes. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FOnMotionDatabaseChanged,
	FGameplayTag, OldStyleTag,
	FGameplayTag, NewStyleTag,
	UObject*, NewDatabase
);

/**
 * Component that periodically queries UUWMotionStyleDatabase to
 * select the PoseSearch database that best matches the character's
 * current animation style.
 *
 * Attach alongside UUWAnimationStyleComponent on any character that
 * uses personality-driven Motion Matching.
 *
 * Evaluation cadence is governed by EvaluationInterval; between
 * evaluations the component does nothing (tick is disabled; it uses
 * a timer instead).
 */
UCLASS(ClassGroup = "UW|Animation", meta = (BlueprintSpawnableComponent))
class UWANIMATION_API UUWMotionStyleComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWMotionStyleComponent();

	// ===== Configuration =====

	/** Data asset mapping style params → PoseSearch databases */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|MotionStyle")
	TObjectPtr<UUWMotionStyleDatabase> StyleDatabase;

	/** How often (seconds) to re-evaluate which database to use */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|MotionStyle", meta = (ClampMin = 0.05, ClampMax = 10.0))
	float EvaluationInterval = 0.5f;

	// ===== Output =====

	/** The currently selected PoseSearch database (resolved) */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|MotionStyle")
	UObject* GetCurrentDatabase() const;

	/** Current blend set (multiple databases with weights) */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|MotionStyle")
	TArray<FUWMotionStyleBlend> GetBlendDatabases() const;

	/** Tag of the currently active style (mirrors the selected entry) */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|MotionStyle")
	FGameplayTag GetCurrentStyleTag() const { return CurrentStyleTag; }

	/** Force an immediate re-evaluation (resets the timer) */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation|MotionStyle")
	void ForceEvaluate();

	// ===== Events =====

	/** Broadcast when the selected PoseSearch database changes */
	UPROPERTY(BlueprintAssignable, Category = "UW|Animation|Events")
	FOnMotionDatabaseChanged OnDatabaseChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Timer-driven evaluation callback */
	void Evaluate();

	/** Cached ref to the sibling AnimationStyleComponent */
	UPROPERTY()
	TObjectPtr<UUWAnimationStyleComponent> StyleComp;

	/** Currently resolved PoseSearch database */
	UPROPERTY()
	TObjectPtr<UObject> CurrentDatabase;

	/** Current style tag (from the selected entry) */
	FGameplayTag CurrentStyleTag;

	/** Cached blend set from the last evaluation */
	TArray<FUWMotionStyleBlend> CachedBlendSet;

	/** Handle for the recurring timer */
	FTimerHandle EvaluationTimerHandle;
};
