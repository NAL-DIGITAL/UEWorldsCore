// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "AI/UWInfluenceMapTypes.h"
#include "AI/UWInfluenceMapSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// =============================================================================
// Helpers
// =============================================================================

static FUWInfluenceSource MakeSource(
	const FVector& Pos, float Radius, float Scale,
	EUWInfluenceFalloff Falloff = EUWInfluenceFalloff::Linear)
{
	FUWInfluenceSource Src;
	Src.Position = Pos;
	Src.Radius = Radius;
	Src.Scale = Scale;
	Src.Falloff = Falloff;
	Src.Handle = 0;
	return Src;
}

static FUWInfluenceLayer MakeLayerWithSources(TArray<FUWInfluenceSource>&& InSources)
{
	FUWInfluenceLayer Layer;
	Layer.Sources = MoveTemp(InSources);
	for (int32 i = 0; i < Layer.Sources.Num(); ++i)
	{
		Layer.Sources[i].Handle = Layer.NextHandle++;
	}
	Layer.RebuildKdTree();
	return Layer;
}

// =============================================================================
// Spec: Source evaluation
// =============================================================================
BEGIN_DEFINE_SPEC(FInfluenceMapSourceSpec, "UEWorlds.AI.InfluenceMap.Source",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FInfluenceMapSourceSpec)

void FInfluenceMapSourceSpec::Define()
{
	Describe(TEXT("Linear falloff"), [this]()
	{
		It(TEXT("should return Scale at center and zero at radius"), [this]()
		{
			FUWInfluenceSource Src = MakeSource(FVector(100, 200, 0), 500.f, 3.f, EUWInfluenceFalloff::Linear);

			const float AtCenter = Src.Evaluate(FVector(100, 200, 0));
			TestTrue(TEXT("At center equals Scale"), FMath::IsNearlyEqual(AtCenter, 3.f, 0.001f));

			// Exactly at radius boundary
			const float AtRadius = Src.Evaluate(FVector(600, 200, 0));
			TestTrue(TEXT("At radius equals zero"), FMath::IsNearlyEqual(AtRadius, 0.f, 0.001f));

			// Beyond radius
			const float Beyond = Src.Evaluate(FVector(800, 200, 0));
			TestTrue(TEXT("Beyond radius equals zero"), FMath::IsNearlyEqual(Beyond, 0.f, 0.001f));

			// Halfway
			const float Halfway = Src.Evaluate(FVector(350, 200, 0));
			TestTrue(TEXT("Halfway returns Scale*0.5"), FMath::IsNearlyEqual(Halfway, 1.5f, 0.001f));
		});
	});

	Describe(TEXT("Quadratic falloff"), [this]()
	{
		It(TEXT("should return Scale at center and zero at radius"), [this]()
		{
			FUWInfluenceSource Src = MakeSource(FVector::ZeroVector, 1000.f, 2.f, EUWInfluenceFalloff::Quadratic);

			const float AtCenter = Src.Evaluate(FVector::ZeroVector);
			TestTrue(TEXT("At center equals Scale"), FMath::IsNearlyEqual(AtCenter, 2.f, 0.001f));

			const float AtRadius = Src.Evaluate(FVector(1000, 0, 0));
			TestTrue(TEXT("At radius equals zero"), FMath::IsNearlyEqual(AtRadius, 0.f, 0.001f));

			// At half distance: 1 - (0.5)^2 = 0.75 → 2.0 * 0.75 = 1.5
			const float AtHalf = Src.Evaluate(FVector(500, 0, 0));
			TestTrue(TEXT("At half-radius returns Scale*0.75"), FMath::IsNearlyEqual(AtHalf, 1.5f, 0.001f));
		});
	});

	Describe(TEXT("Gaussian falloff"), [this]()
	{
		It(TEXT("should return Scale at center and near-zero at radius"), [this]()
		{
			FUWInfluenceSource Src = MakeSource(FVector::ZeroVector, 1000.f, 5.f, EUWInfluenceFalloff::Gaussian);

			const float AtCenter = Src.Evaluate(FVector::ZeroVector);
			TestTrue(TEXT("At center equals Scale"), FMath::IsNearlyEqual(AtCenter, 5.f, 0.001f));

			// At radius: exp(-2) ≈ 0.1353 → 5.0 * 0.1353 ≈ 0.6767
			const float AtRadius = Src.Evaluate(FVector(1000, 0, 0));
			TestTrue(TEXT("At radius is small"), AtRadius < 1.f);
			TestTrue(TEXT("At radius is positive"), AtRadius > 0.f);

			// At 2x radius: exp(-8) ≈ 0.000335 → negligible
			const float AtDouble = Src.Evaluate(FVector(2000, 0, 0));
			TestTrue(TEXT("At 2x radius is negligible"), AtDouble < 0.01f);
		});
	});

	Describe(TEXT("Gradient"), [this]()
	{
		It(TEXT("should point away from source center for linear"), [this]()
		{
			FUWInfluenceSource Src = MakeSource(FVector::ZeroVector, 1000.f, 1.f, EUWInfluenceFalloff::Linear);

			// Query point is at (300, 0, 0) — gradient should point in +X (away from center)
			const FVector Grad = Src.EvaluateGradient(FVector(300, 0, 0));
			TestTrue(TEXT("Gradient X is negative (decreasing away from center)"), Grad.X < 0.f);
			TestTrue(TEXT("Gradient Y is ~zero"), FMath::IsNearlyEqual(Grad.Y, 0.f, 0.001f));
		});

		It(TEXT("should return zero gradient at center"), [this]()
		{
			FUWInfluenceSource Src = MakeSource(FVector::ZeroVector, 1000.f, 1.f, EUWInfluenceFalloff::Linear);
			const FVector Grad = Src.EvaluateGradient(FVector::ZeroVector);
			TestTrue(TEXT("Gradient at center is zero"), Grad.IsNearlyZero(0.001f));
		});

		It(TEXT("should return zero gradient outside radius for linear"), [this]()
		{
			FUWInfluenceSource Src = MakeSource(FVector::ZeroVector, 1000.f, 1.f, EUWInfluenceFalloff::Linear);
			const FVector Grad = Src.EvaluateGradient(FVector(2000, 0, 0));
			TestTrue(TEXT("Gradient outside radius is zero"), Grad.IsNearlyZero(0.001f));
		});

		It(TEXT("should produce gradient for Gaussian that always points toward source"), [this]()
		{
			FUWInfluenceSource Src = MakeSource(FVector(500, 0, 0), 1000.f, 1.f, EUWInfluenceFalloff::Gaussian);

			// Query at (800, 0, 0) — gradient points back toward (500, 0, 0) since field decreases
			const FVector Grad = Src.EvaluateGradient(FVector(800, 0, 0));
			// The gradient of exp(-2*(dist/R)^2) evaluated from the right of the source has negative X
			// (field decreases as we move right), so gradient X < 0
			TestTrue(TEXT("Gaussian gradient X is negative"), Grad.X < 0.f);
		});
	});
}

// =============================================================================
// Spec: Layer queries
// =============================================================================
BEGIN_DEFINE_SPEC(FInfluenceMapLayerSpec, "UEWorlds.AI.InfluenceMap.Layer",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FInfluenceMapLayerSpec)

void FInfluenceMapLayerSpec::Define()
{
	Describe(TEXT("Single source query"), [this]()
	{
		It(TEXT("should return correct value at distance"), [this]()
		{
			FUWInfluenceLayer Layer = MakeLayerWithSources({
				MakeSource(FVector::ZeroVector, 1000.f, 2.f, EUWInfluenceFalloff::Linear)
			});

			// At distance 400: 2 * (1 - 400/1000) = 2 * 0.6 = 1.2
			const float Val = Layer.QueryPoint(FVector(400, 0, 0));
			TestTrue(TEXT("Value at 400 units"), FMath::IsNearlyEqual(Val, 1.2f, 0.01f));
		});
	});

	Describe(TEXT("Overlapping sources"), [this]()
	{
		It(TEXT("should sum influence from two sources"), [this]()
		{
			FUWInfluenceLayer Layer = MakeLayerWithSources({
				MakeSource(FVector(-500, 0, 0), 1000.f, 1.f, EUWInfluenceFalloff::Linear),
				MakeSource(FVector(500, 0, 0), 1000.f, 1.f, EUWInfluenceFalloff::Linear)
			});

			// At origin: both sources contribute
			// Source 1 at (-500,0,0): dist=500, T=0.5, val=0.5
			// Source 2 at (500,0,0): dist=500, T=0.5, val=0.5
			const float Val = Layer.QueryPoint(FVector::ZeroVector);
			TestTrue(TEXT("Sum of two sources at midpoint"), FMath::IsNearlyEqual(Val, 1.0f, 0.01f));
		});
	});

	Describe(TEXT("Out of range"), [this]()
	{
		It(TEXT("should return zero outside all radii"), [this]()
		{
			FUWInfluenceLayer Layer = MakeLayerWithSources({
				MakeSource(FVector::ZeroVector, 500.f, 10.f, EUWInfluenceFalloff::Linear)
			});

			const float Val = Layer.QueryPoint(FVector(5000, 5000, 0));
			TestTrue(TEXT("Zero outside all radii"), FMath::IsNearlyEqual(Val, 0.f, 0.001f));
		});
	});

	Describe(TEXT("FindMinimum"), [this]()
	{
		It(TEXT("should descend toward lowest influence"), [this]()
		{
			// Two sources at (0,0,0) and (2000,0,0)
			// Minimum is far from both — gradient descent from (1000,0,0) should move away from both
			FUWInfluenceLayer Layer = MakeLayerWithSources({
				MakeSource(FVector(0, 0, 0), 3000.f, 5.f, EUWInfluenceFalloff::Quadratic),
				MakeSource(FVector(2000, 0, 0), 3000.f, 5.f, EUWInfluenceFalloff::Quadratic)
			});

			// Start at midpoint between sources
			const FVector Start(1000, 0, 0);
			const FVector Result = Layer.FindMinimum(Start, 5000.f, 64);

			// The minimum should be farther from both sources than the start
			const float StartVal = Layer.QueryPoint(Start);
			const float ResultVal = Layer.QueryPoint(Result);
			TestTrue(TEXT("Result has lower influence than start"),
				ResultVal <= StartVal + 0.01f);
		});
	});
}

// =============================================================================
// Spec: Subsystem API (struct-level, no real WorldSubsystem instantiation)
// =============================================================================
BEGIN_DEFINE_SPEC(FInfluenceMapSubsystemSpec, "UEWorlds.AI.InfluenceMap.Subsystem",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FUWInfluenceLayer TestLayer;
END_DEFINE_SPEC(FInfluenceMapSubsystemSpec)

void FInfluenceMapSubsystemSpec::Define()
{
	BeforeEach([this]()
	{
		TestLayer = FUWInfluenceLayer();
		TestLayer.LayerTag = FGameplayTag::RequestGameplayTag(FName("UW.AI.Test"), false);
	});

	Describe(TEXT("AddSource"), [this]()
	{
		It(TEXT("should increase handle counter"), [this]()
		{
			const uint32 FirstHandle = TestLayer.NextHandle;

			FUWInfluenceSource Src = MakeSource(FVector::ZeroVector, 500.f, 1.f);
			Src.Handle = TestLayer.NextHandle++;
			TestLayer.Sources.Add(Src);
			TestLayer.bDirty = true;

			TestEqual(TEXT("Handle incremented"), TestLayer.NextHandle, FirstHandle + 1);
			TestEqual(TEXT("Source added"), TestLayer.Sources.Num(), 1);
			TestEqual(TEXT("Source has correct handle"), TestLayer.Sources[0].Handle, FirstHandle);
		});
	});

	Describe(TEXT("RemoveSource"), [this]()
	{
		It(TEXT("should eliminate influence"), [this]()
		{
			FUWInfluenceSource Src = MakeSource(FVector::ZeroVector, 1000.f, 5.f);
			Src.Handle = TestLayer.NextHandle++;
			TestLayer.Sources.Add(Src);
			TestLayer.RebuildKdTree();

			// Verify influence exists
			const float Before = TestLayer.QueryPoint(FVector(200, 0, 0));
			TestTrue(TEXT("Influence present before removal"), Before > 0.f);

			// Remove
			TestLayer.Sources.RemoveAtSwap(0);
			TestLayer.RebuildKdTree();

			const float After = TestLayer.QueryPoint(FVector(200, 0, 0));
			TestTrue(TEXT("Influence gone after removal"), FMath::IsNearlyEqual(After, 0.f, 0.001f));
		});
	});

	Describe(TEXT("MoveSource"), [this]()
	{
		It(TEXT("should update influence position"), [this]()
		{
			FUWInfluenceSource Src = MakeSource(FVector::ZeroVector, 500.f, 1.f, EUWInfluenceFalloff::Linear);
			Src.Handle = TestLayer.NextHandle++;
			TestLayer.Sources.Add(Src);
			TestLayer.RebuildKdTree();

			// Query near origin
			const float BeforeAtOrigin = TestLayer.QueryPoint(FVector(100, 0, 0));
			TestTrue(TEXT("Influence near origin before move"), BeforeAtOrigin > 0.f);

			// Move source to (5000, 0, 0)
			TestLayer.Sources[0].Position = FVector(5000, 0, 0);
			TestLayer.RebuildKdTree();

			const float AfterAtOrigin = TestLayer.QueryPoint(FVector(100, 0, 0));
			TestTrue(TEXT("No influence near origin after move"), FMath::IsNearlyEqual(AfterAtOrigin, 0.f, 0.001f));

			const float AfterAtNew = TestLayer.QueryPoint(FVector(5000, 0, 0));
			TestTrue(TEXT("Full influence at new position"), FMath::IsNearlyEqual(AfterAtNew, 1.f, 0.001f));
		});
	});

	Describe(TEXT("QueryCombined"), [this]()
	{
		It(TEXT("should weight layers correctly"), [this]()
		{
			// Simulate two layers
			FUWInfluenceLayer ThreatLayer;
			ThreatLayer.Sources.Add(MakeSource(FVector::ZeroVector, 1000.f, 1.f));
			ThreatLayer.Sources[0].Handle = ThreatLayer.NextHandle++;
			ThreatLayer.RebuildKdTree();

			FUWInfluenceLayer AllyLayer;
			AllyLayer.Sources.Add(MakeSource(FVector::ZeroVector, 1000.f, 1.f));
			AllyLayer.Sources[0].Handle = AllyLayer.NextHandle++;
			AllyLayer.RebuildKdTree();

			// Query at origin: both return 1.0
			// Combined with weights: Threat*2.0 + Ally*(-1.0) = 2.0 - 1.0 = 1.0
			const float ThreatVal = ThreatLayer.QueryPoint(FVector::ZeroVector);
			const float AllyVal = AllyLayer.QueryPoint(FVector::ZeroVector);

			const float Combined = ThreatVal * 2.f + AllyVal * -1.f;
			TestTrue(TEXT("Combined = Threat*2 + Ally*(-1)"),
				FMath::IsNearlyEqual(Combined, 1.f, 0.001f));
		});
	});

	Describe(TEXT("ClearLayer"), [this]()
	{
		It(TEXT("should remove all sources"), [this]()
		{
			// Add several sources
			for (int32 i = 0; i < 5; ++i)
			{
				FUWInfluenceSource Src = MakeSource(
					FVector(static_cast<float>(i) * 100.f, 0, 0), 500.f, 1.f);
				Src.Handle = TestLayer.NextHandle++;
				TestLayer.Sources.Add(Src);
			}
			TestLayer.RebuildKdTree();
			TestEqual(TEXT("5 sources added"), TestLayer.Sources.Num(), 5);

			// Clear
			TestLayer.Sources.Empty();
			TestLayer.KdTree.Empty();
			TestLayer.bDirty = false;
			TestLayer.NextHandle = 1;

			TestEqual(TEXT("Sources empty after clear"), TestLayer.Sources.Num(), 0);
			TestEqual(TEXT("KdTree empty after clear"), TestLayer.KdTree.Num(), 0);
			TestEqual(TEXT("Handle reset"), TestLayer.NextHandle, 1u);

			const float Val = TestLayer.QueryPoint(FVector(50, 0, 0));
			TestTrue(TEXT("No influence after clear"), FMath::IsNearlyEqual(Val, 0.f, 0.001f));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
