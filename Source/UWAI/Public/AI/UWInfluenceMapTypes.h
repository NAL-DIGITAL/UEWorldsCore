// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWInfluenceMapTypes.generated.h"

// =============================================================================
// EUWInfluenceFalloff — Radial falloff function for influence sources
// =============================================================================

UENUM(BlueprintType)
enum class EUWInfluenceFalloff : uint8
{
	/** max(1 - dist/radius, 0) */
	Linear,
	/** max(1 - (dist/radius)^2, 0) */
	Quadratic,
	/** exp(-(dist/radius)^2 * 2) — never exactly zero, but negligible past radius */
	Gaussian
};

// =============================================================================
// FUWInfluenceSource — A single influence emitter with position, radius, falloff
// =============================================================================

USTRUCT(BlueprintType)
struct UWAI_API FUWInfluenceSource
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Influence")
	FVector Position = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Influence")
	float Radius = 1000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Influence")
	float Scale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Influence")
	EUWInfluenceFalloff Falloff = EUWInfluenceFalloff::Linear;

	/** Unique ID assigned by subsystem (not serialised) */
	uint32 Handle = 0;

	/** Evaluate this source's contribution at a query point */
	float Evaluate(const FVector& QueryPoint) const;

	/** Partial derivative (gradient) at query point — points away from source center */
	FVector EvaluateGradient(const FVector& QueryPoint) const;
};

// =============================================================================
// FUWKdTreeNode — Internal K-D tree node for spatial queries
// =============================================================================

struct FUWKdTreeNode
{
	FVector Position;
	int32 SourceIndex = -1;
	int32 LeftChild = -1;
	int32 RightChild = -1;
	uint8 SplitAxis = 0; // 0=X, 1=Y, 2=Z
};

// =============================================================================
// FUWInfluenceLayer — Named influence layer with K-D tree acceleration
// =============================================================================

struct UWAI_API FUWInfluenceLayer
{
	FGameplayTag LayerTag;
	TArray<FUWInfluenceSource> Sources;
	TArray<FUWKdTreeNode> KdTree;
	uint32 NextHandle = 1;
	bool bDirty = true;

	/** Build balanced K-D tree from Sources array */
	void RebuildKdTree();

	/** Find all source indices within Radius of QueryPoint */
	void FindSourcesInRadius(const FVector& QueryPoint, float QueryRadius,
		TArray<int32>& OutIndices) const;

	/** Sum influence from all sources whose radius overlaps QueryPoint */
	float QueryPoint(const FVector& QueryPosition) const;

	/** Sum gradient from all sources whose radius overlaps QueryPoint */
	FVector QueryGradient(const FVector& QueryPosition) const;

	/**
	 * Gradient descent to find local minimum of the influence field.
	 * Starts at Origin, takes steps in the negative gradient direction,
	 * clamped to SearchRadius from Origin.
	 */
	FVector FindMinimum(const FVector& Origin, float SearchRadius,
		int32 MaxSteps = 32) const;

private:
	/** Recursive K-D tree build — returns index of created node in KdTree array */
	int32 BuildKdTreeRecursive(TArray<int32>& Indices, int32 Start, int32 End, int32 Depth);

	/** Recursive range query on K-D tree */
	void RangeQueryRecursive(int32 NodeIndex, const FVector& QueryPoint,
		float RadiusSq, TArray<int32>& OutIndices) const;
};
