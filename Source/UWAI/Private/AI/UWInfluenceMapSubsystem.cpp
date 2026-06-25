// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWInfluenceMapSubsystem.h"
#include "UWAI.h"
#include "Algo/Sort.h"

// =============================================================================
// FUWInfluenceSource
// =============================================================================

float FUWInfluenceSource::Evaluate(const FVector& QueryPoint) const
{
	const float Dist = FVector::Dist(QueryPoint, Position);

	if (Radius <= 0.f)
	{
		return 0.f;
	}

	const float T = Dist / Radius;

	switch (Falloff)
	{
	case EUWInfluenceFalloff::Linear:
		return Scale * FMath::Max(1.f - T, 0.f);

	case EUWInfluenceFalloff::Quadratic:
		return Scale * FMath::Max(1.f - T * T, 0.f);

	case EUWInfluenceFalloff::Gaussian:
		return Scale * FMath::Exp(-2.f * T * T);

	default:
		return 0.f;
	}
}

FVector FUWInfluenceSource::EvaluateGradient(const FVector& QueryPoint) const
{
	if (Radius <= 0.f)
	{
		return FVector::ZeroVector;
	}

	const FVector Delta = QueryPoint - Position;
	const float Dist = Delta.Size();

	switch (Falloff)
	{
	case EUWInfluenceFalloff::Linear:
	{
		if (Dist <= UE_KINDA_SMALL_NUMBER || Dist >= Radius)
		{
			return FVector::ZeroVector;
		}
		// d/dP [ Scale * (1 - dist/R) ] = -Scale * (P - Pos) / (R * dist)
		return -Scale * Delta / (Radius * Dist);
	}

	case EUWInfluenceFalloff::Quadratic:
	{
		if (Dist <= UE_KINDA_SMALL_NUMBER || Dist >= Radius)
		{
			return FVector::ZeroVector;
		}
		// d/dP [ Scale * (1 - (dist/R)^2) ] = -2 * Scale * (P - Pos) / R^2
		const float RadiusSq = Radius * Radius;
		return -2.f * Scale * Delta / RadiusSq;
	}

	case EUWInfluenceFalloff::Gaussian:
	{
		// d/dP [ Scale * exp(-2*(dist/R)^2) ] = -4 * Scale * (P-Pos) / R^2 * exp(-2*(dist/R)^2)
		const float RadiusSq = Radius * Radius;
		const float T = Dist / Radius;
		const float Gauss = FMath::Exp(-2.f * T * T);
		return -4.f * Scale * Delta / RadiusSq * Gauss;
	}

	default:
		return FVector::ZeroVector;
	}
}

// =============================================================================
// FUWInfluenceLayer — K-D tree
// =============================================================================

void FUWInfluenceLayer::RebuildKdTree()
{
	KdTree.Reset();
	bDirty = false;

	const int32 Num = Sources.Num();
	if (Num == 0)
	{
		return;
	}

	// Pre-allocate: a balanced binary tree over N elements needs N nodes
	KdTree.Reserve(Num);

	TArray<int32> Indices;
	Indices.SetNum(Num);
	for (int32 i = 0; i < Num; ++i)
	{
		Indices[i] = i;
	}

	BuildKdTreeRecursive(Indices, 0, Num, 0);
}

int32 FUWInfluenceLayer::BuildKdTreeRecursive(TArray<int32>& Indices, int32 Start, int32 End, int32 Depth)
{
	if (Start >= End)
	{
		return -1;
	}

	const uint8 Axis = static_cast<uint8>(Depth % 3);

	// Sort range by split axis
	Algo::Sort(MakeArrayView(&Indices[Start], End - Start), [this, Axis](int32 A, int32 B)
	{
		return Sources[A].Position[Axis] < Sources[B].Position[Axis];
	});

	const int32 Mid = Start + (End - Start) / 2;
	const int32 SrcIdx = Indices[Mid];

	FUWKdTreeNode Node;
	Node.Position = Sources[SrcIdx].Position;
	Node.SourceIndex = SrcIdx;
	Node.SplitAxis = Axis;

	const int32 NodeIndex = KdTree.Add(Node);

	// Recurse left and right
	const int32 Left = BuildKdTreeRecursive(Indices, Start, Mid, Depth + 1);
	const int32 Right = BuildKdTreeRecursive(Indices, Mid + 1, End, Depth + 1);

	KdTree[NodeIndex].LeftChild = Left;
	KdTree[NodeIndex].RightChild = Right;

	return NodeIndex;
}

void FUWInfluenceLayer::FindSourcesInRadius(const FVector& QueryPoint, float QueryRadius,
	TArray<int32>& OutIndices) const
{
	OutIndices.Reset();
	if (KdTree.Num() == 0)
	{
		return;
	}
	const float RadiusSq = QueryRadius * QueryRadius;
	RangeQueryRecursive(0, QueryPoint, RadiusSq, OutIndices);
}

void FUWInfluenceLayer::RangeQueryRecursive(int32 NodeIndex, const FVector& QueryPoint,
	float RadiusSq, TArray<int32>& OutIndices) const
{
	if (NodeIndex < 0 || NodeIndex >= KdTree.Num())
	{
		return;
	}

	const FUWKdTreeNode& Node = KdTree[NodeIndex];

	// Check this node
	const float DistSq = FVector::DistSquared(QueryPoint, Node.Position);
	if (DistSq <= RadiusSq)
	{
		OutIndices.Add(Node.SourceIndex);
	}

	// Distance on split axis
	const float AxisDelta = QueryPoint[Node.SplitAxis] - Node.Position[Node.SplitAxis];
	const float AxisDeltaSq = AxisDelta * AxisDelta;

	// Determine near/far children
	const int32 Near = (AxisDelta <= 0.f) ? Node.LeftChild : Node.RightChild;
	const int32 Far = (AxisDelta <= 0.f) ? Node.RightChild : Node.LeftChild;

	// Always search near side
	RangeQueryRecursive(Near, QueryPoint, RadiusSq, OutIndices);

	// Only search far side if splitting plane is within search radius
	if (AxisDeltaSq <= RadiusSq)
	{
		RangeQueryRecursive(Far, QueryPoint, RadiusSq, OutIndices);
	}
}

float FUWInfluenceLayer::QueryPoint(const FVector& QueryPosition) const
{
	if (Sources.Num() == 0)
	{
		return 0.f;
	}

	// Find the maximum radius across all sources so we can use the K-D tree
	// to narrow the search to sources that could possibly contribute
	float MaxRadius = 0.f;
	for (const FUWInfluenceSource& Src : Sources)
	{
		MaxRadius = FMath::Max(MaxRadius, Src.Radius);
	}

	if (KdTree.Num() == 0)
	{
		// No K-D tree built yet — brute-force
		float Sum = 0.f;
		for (const FUWInfluenceSource& Src : Sources)
		{
			Sum += Src.Evaluate(QueryPosition);
		}
		return Sum;
	}

	TArray<int32> NearbyIndices;
	FindSourcesInRadius(QueryPosition, MaxRadius, NearbyIndices);

	float Sum = 0.f;
	for (int32 Idx : NearbyIndices)
	{
		Sum += Sources[Idx].Evaluate(QueryPosition);
	}
	return Sum;
}

FVector FUWInfluenceLayer::QueryGradient(const FVector& QueryPosition) const
{
	if (Sources.Num() == 0)
	{
		return FVector::ZeroVector;
	}

	float MaxRadius = 0.f;
	for (const FUWInfluenceSource& Src : Sources)
	{
		MaxRadius = FMath::Max(MaxRadius, Src.Radius);
	}

	if (KdTree.Num() == 0)
	{
		FVector Sum = FVector::ZeroVector;
		for (const FUWInfluenceSource& Src : Sources)
		{
			Sum += Src.EvaluateGradient(QueryPosition);
		}
		return Sum;
	}

	TArray<int32> NearbyIndices;
	FindSourcesInRadius(QueryPosition, MaxRadius, NearbyIndices);

	FVector Sum = FVector::ZeroVector;
	for (int32 Idx : NearbyIndices)
	{
		Sum += Sources[Idx].EvaluateGradient(QueryPosition);
	}
	return Sum;
}

FVector FUWInfluenceLayer::FindMinimum(const FVector& Origin, float SearchRadius,
	int32 MaxSteps) const
{
	FVector Current = Origin;

	// Adaptive step size: start at fraction of search radius, decay
	float StepScale = SearchRadius * 0.1f;

	for (int32 Step = 0; Step < MaxSteps; ++Step)
	{
		const FVector Grad = QueryGradient(Current);

		if (Grad.IsNearlyZero(UE_KINDA_SMALL_NUMBER))
		{
			break;
		}

		// Step in negative gradient direction (toward minimum)
		const FVector Direction = -Grad.GetSafeNormal();
		FVector NextPos = Current + Direction * StepScale;

		// Clamp to search radius from origin
		const FVector OffsetFromOrigin = NextPos - Origin;
		if (OffsetFromOrigin.SizeSquared() > SearchRadius * SearchRadius)
		{
			NextPos = Origin + OffsetFromOrigin.GetSafeNormal() * SearchRadius;
		}

		// Check if we actually decreased: if not, halve step
		const float CurrentVal = QueryPoint(Current);
		const float NextVal = QueryPoint(NextPos);

		if (NextVal < CurrentVal)
		{
			Current = NextPos;
		}
		else
		{
			StepScale *= 0.5f;
			if (StepScale < 1.f)
			{
				break;
			}
		}
	}

	return Current;
}

// =============================================================================
// UUWInfluenceMapSubsystem
// =============================================================================

void UUWInfluenceMapSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	TickHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &UUWInfluenceMapSubsystem::TickSubsystem),
		0.0f);

	UE_LOG(LogUWAI, Log, TEXT("UWInfluenceMapSubsystem: Initialized"));
}

void UUWInfluenceMapSubsystem::Deinitialize()
{
	if (TickHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
		TickHandle.Reset();
	}

	Layers.Empty();

	UE_LOG(LogUWAI, Log, TEXT("UWInfluenceMapSubsystem: Deinitialized"));

	Super::Deinitialize();
}

bool UUWInfluenceMapSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UUWInfluenceMapSubsystem::TickSubsystem(float DeltaTime)
{
	for (auto& Pair : Layers)
	{
		FUWInfluenceLayer& Layer = Pair.Value;
		if (Layer.bDirty)
		{
			Layer.RebuildKdTree();
		}
	}
	return true;
}

FUWInfluenceLayer& UUWInfluenceMapSubsystem::GetOrCreateLayer(FGameplayTag LayerTag)
{
	FUWInfluenceLayer* Existing = Layers.Find(LayerTag);
	if (Existing)
	{
		return *Existing;
	}

	FUWInfluenceLayer& NewLayer = Layers.Add(LayerTag);
	NewLayer.LayerTag = LayerTag;
	return NewLayer;
}

const FUWInfluenceLayer* UUWInfluenceMapSubsystem::FindLayer(FGameplayTag LayerTag) const
{
	return Layers.Find(LayerTag);
}

int32 UUWInfluenceMapSubsystem::AddSource(FGameplayTag LayerTag, FVector Position, float Radius,
	float Scale, EUWInfluenceFalloff Falloff)
{
	FUWInfluenceLayer& Layer = GetOrCreateLayer(LayerTag);

	FUWInfluenceSource Source;
	Source.Position = Position;
	Source.Radius = Radius;
	Source.Scale = Scale;
	Source.Falloff = Falloff;
	Source.Handle = Layer.NextHandle++;

	Layer.Sources.Add(Source);
	Layer.bDirty = true;

	UE_LOG(LogUWAI, Verbose, TEXT("UWInfluenceMap: Added source handle=%u to layer [%s] at (%s) R=%.0f S=%.1f"),
		Source.Handle, *LayerTag.ToString(), *Position.ToString(), Radius, Scale);

	return Source.Handle;
}

void UUWInfluenceMapSubsystem::RemoveSource(FGameplayTag LayerTag, int32 Handle)
{
	FUWInfluenceLayer* Layer = Layers.Find(LayerTag);
	if (!Layer)
	{
		return;
	}

	const int32 Idx = Layer->Sources.IndexOfByPredicate([Handle](const FUWInfluenceSource& S)
	{
		return S.Handle == Handle;
	});

	if (Idx != INDEX_NONE)
	{
		Layer->Sources.RemoveAtSwap(Idx);
		Layer->bDirty = true;

		UE_LOG(LogUWAI, Verbose, TEXT("UWInfluenceMap: Removed source handle=%u from layer [%s]"),
			Handle, *LayerTag.ToString());
	}
}

void UUWInfluenceMapSubsystem::MoveSource(FGameplayTag LayerTag, int32 Handle, FVector NewPosition)
{
	FUWInfluenceLayer* Layer = Layers.Find(LayerTag);
	if (!Layer)
	{
		return;
	}

	FUWInfluenceSource* Source = Layer->Sources.FindByPredicate([Handle](const FUWInfluenceSource& S)
	{
		return S.Handle == Handle;
	});

	if (Source)
	{
		Source->Position = NewPosition;
		Layer->bDirty = true;
	}
}

float UUWInfluenceMapSubsystem::QueryInfluence(FGameplayTag LayerTag, FVector Position) const
{
	const FUWInfluenceLayer* Layer = FindLayer(LayerTag);
	if (!Layer)
	{
		return 0.f;
	}
	return Layer->QueryPoint(Position);
}

float UUWInfluenceMapSubsystem::QueryCombined(const TMap<FGameplayTag, float>& LayerWeights,
	FVector Position) const
{
	float Result = 0.f;

	for (const auto& Pair : LayerWeights)
	{
		const FUWInfluenceLayer* Layer = FindLayer(Pair.Key);
		if (Layer)
		{
			Result += Layer->QueryPoint(Position) * Pair.Value;
		}
	}

	return Result;
}

FVector UUWInfluenceMapSubsystem::FindMinimum(FGameplayTag LayerTag, FVector Origin,
	float SearchRadius) const
{
	const FUWInfluenceLayer* Layer = FindLayer(LayerTag);
	if (!Layer)
	{
		return Origin;
	}
	return Layer->FindMinimum(Origin, SearchRadius);
}

void UUWInfluenceMapSubsystem::ClearLayer(FGameplayTag LayerTag)
{
	FUWInfluenceLayer* Layer = Layers.Find(LayerTag);
	if (Layer)
	{
		Layer->Sources.Empty();
		Layer->KdTree.Empty();
		Layer->bDirty = false;
		Layer->NextHandle = 1;

		UE_LOG(LogUWAI, Verbose, TEXT("UWInfluenceMap: Cleared layer [%s]"), *LayerTag.ToString());
	}
}
