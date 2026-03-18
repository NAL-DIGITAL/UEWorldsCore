// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWAnimationSubsystem.generated.h"

class FUWAnimOnnxModel;
class UUWMotionStyleDatabase;

/**
 * UUWAnimationSubsystem — world subsystem managing shared animation resources.
 *
 * Responsibilities:
 * - ONNX model cache: prevents per-NPC duplication of expensive ML models.
 *   Thread-safe load/cache/release with shared ownership.
 * - LOD management: periodically computes animation LOD levels for all
 *   registered actors based on camera distance, allowing inference components
 *   to throttle their update rate.
 * - Style database registry: maps context tags (e.g., indoor, combat) to
 *   UUWMotionStyleDatabase assets so components can resolve the correct
 *   database for their current context.
 * - Inference statistics: aggregated frame-level stats for profiling.
 *
 * Only created for game worlds (not editor preview or menus).
 */
UCLASS()
class UWANIMATION_API UUWAnimationSubsystem : public UWorldSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	UUWAnimationSubsystem();

	// ========== Lifecycle ==========

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	// FTickableGameObject interface
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return true; }
	virtual bool IsTickableInEditor() const override { return false; }

	// ========== Model Cache ==========

	/**
	 * Get an ONNX model from cache, or load it from file if not cached.
	 * Thread-safe. Multiple callers sharing the same ModelPath receive the same instance.
	 *
	 * @param ModelPath     Path to the .onnx file on disk.
	 * @param RuntimeName   NNE runtime to use (default: CPU ORT).
	 * @return Shared pointer to the model, or nullptr on failure.
	 */
	TSharedPtr<FUWAnimOnnxModel> GetOrLoadModel(const FString& ModelPath, const FString& RuntimeName = TEXT("NNERuntimeORTCpu"));

	/**
	 * Asynchronously preload an ONNX model into the cache.
	 * If the model is already cached this is a no-op.
	 *
	 * @param ModelPath     Path to the .onnx file on disk.
	 * @param RuntimeName   NNE runtime to use.
	 */
	void PreloadModel(const FString& ModelPath, const FString& RuntimeName = TEXT("NNERuntimeORTCpu"));

	/**
	 * Release a model from the cache.
	 * The model is only destroyed when all external shared pointers are also released.
	 *
	 * @param ModelPath     Path key used during load.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation")
	void ReleaseModel(const FString& ModelPath);

	/** Number of models currently held in the cache. */
	UFUNCTION(BlueprintPure, Category = "UW|Animation")
	int32 GetLoadedModelCount() const;

	// ========== LOD Management ==========

	/**
	 * Register an actor for animation LOD tracking.
	 * Typically called from BeginPlay of ML animation components.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation")
	void RegisterAnimatedActor(AActor* Actor);

	/**
	 * Unregister an actor from animation LOD tracking.
	 * Typically called from EndPlay of ML animation components.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation")
	void UnregisterAnimatedActor(AActor* Actor);

	/**
	 * Compute the animation LOD level for an actor based on camera distance.
	 *   LOD 0: < LODDistances[0] — full ML inference rate
	 *   LOD 1: < LODDistances[1] — half rate
	 *   LOD 2: < LODDistances[2] — quarter rate
	 *   LOD 3: beyond all thresholds — no ML, motion matching only
	 *
	 * @param Actor     Actor to evaluate.
	 * @return LOD level 0-3.
	 */
	UFUNCTION(BlueprintPure, Category = "UW|Animation")
	int32 ComputeLODLevel(const AActor* Actor) const;

	/** Configurable distance thresholds for LOD transitions (in world units). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|LOD")
	TArray<float> LODDistances;

	// ========== Style Database Registry ==========

	/**
	 * Register a motion style database for a specific context.
	 *
	 * @param Database      The style database asset.
	 * @param ContextTag    Context tag (e.g., UW.Anim.Context.Indoor, UW.Anim.Context.Combat).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation")
	void RegisterStyleDatabase(UUWMotionStyleDatabase* Database, FGameplayTag ContextTag);

	/**
	 * Look up the style database for a context tag.
	 * Returns the DefaultStyleDatabase if no specific database is registered for the tag.
	 *
	 * @param ContextTag    Context tag to look up.
	 * @return The matching style database, or DefaultStyleDatabase, or nullptr.
	 */
	UFUNCTION(BlueprintPure, Category = "UW|Animation")
	UUWMotionStyleDatabase* GetStyleDatabase(FGameplayTag ContextTag) const;

	/** Fallback style database used when no context-specific database is registered. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation")
	TObjectPtr<UUWMotionStyleDatabase> DefaultStyleDatabase;

	// ========== Statistics ==========

	/** Number of actors currently running ML inference. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Animation|Stats")
	int32 ActiveMLActors = 0;

	/** Rolling average inference time in milliseconds. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Animation|Stats")
	float AverageInferenceTimeMs = 0.0f;

	/** Number of inferences completed in the current frame. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Animation|Stats")
	int64 TotalInferencesThisFrame = 0;

	/**
	 * Report a completed inference for statistics tracking.
	 * Called by inference components after each RunSync/RunAsync completion.
	 *
	 * @param TimeMs    Duration of the inference in milliseconds.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation|Stats")
	void ReportInference(float TimeMs);

private:
	/** Get the camera location for LOD distance calculations. */
	FVector GetPrimaryCameraLocation() const;

	/** Update LOD levels for a batch of registered actors. */
	void UpdateLODBatch(int32 StartIndex, int32 EndIndex);

	// ----- Model Cache -----

	/** Protects ModelCache for thread-safe access. */
	mutable FCriticalSection ModelCacheLock;

	/** Cached ONNX models keyed by file path. */
	TMap<FString, TSharedPtr<FUWAnimOnnxModel>> ModelCache;

	// ----- LOD Tracking -----

	/** All actors registered for animation LOD management. */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> RegisteredActors;

	/** Time accumulator for staggered LOD updates. */
	float LODUpdateAccumulator = 0.0f;

	/** How often to perform a full LOD update pass (seconds). */
	static constexpr float LODUpdateInterval = 0.5f;

	/** Current batch start index for staggered LOD processing. */
	int32 LODBatchIndex = 0;

	// ----- Style Database Registry -----

	/** Context tag → style database mapping. */
	UPROPERTY()
	TMap<FGameplayTag, TObjectPtr<UUWMotionStyleDatabase>> StyleDatabaseRegistry;

	// ----- Stats -----

	/** Accumulator for computing rolling average inference time. */
	float InferenceTimeAccumulator = 0.0f;

	/** Number of inferences accumulated for the current average window. */
	int32 InferenceCountAccumulator = 0;

	/** How often to recalculate the rolling average (seconds). */
	static constexpr float StatsUpdateInterval = 1.0f;

	/** Time accumulator for stats window. */
	float StatsAccumulator = 0.0f;
};
