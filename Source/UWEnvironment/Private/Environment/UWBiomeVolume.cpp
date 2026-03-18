// Copyright NALWorlds Team. All Rights Reserved.

#include "Environment/UWBiomeVolume.h"
#include "Environment/UWBiomeData.h"
#include "Environment/UWBiomeSubsystem.h"
#include "Components/BoxComponent.h"
#include "UWEnvironment.h"

AUWBiomeVolume::AUWBiomeVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	BiomeExtent = CreateDefaultSubobject<UBoxComponent>(TEXT("BiomeExtent"));
	RootComponent = BiomeExtent;

	// Default to a reasonably large region (50m x 50m x 25m)
	BiomeExtent->SetBoxExtent(FVector(5000.0f, 5000.0f, 2500.0f));
	BiomeExtent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BiomeExtent->SetGenerateOverlapEvents(false);

#if WITH_EDITORONLY_DATA
	BiomeExtent->SetLineThickness(3.0f);
#endif
}

void AUWBiomeVolume::BeginPlay()
{
	Super::BeginPlay();

	if (UWorld* World = GetWorld())
	{
		if (UUWBiomeSubsystem* BiomeSub = World->GetSubsystem<UUWBiomeSubsystem>())
		{
			BiomeSub->RegisterBiome(this);
		}
	}

	if (BiomeData)
	{
		UE_LOG(LogUWEnvironment, Verbose, TEXT("BiomeVolume '%s': BeginPlay, biome='%s', priority=%d"),
			*GetName(), *BiomeData->BiomeName.ToString(), Priority);
	}
	else
	{
		UE_LOG(LogUWEnvironment, Warning, TEXT("BiomeVolume '%s': BeginPlay with no BiomeData assigned"), *GetName());
	}
}

void AUWBiomeVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UUWBiomeSubsystem* BiomeSub = World->GetSubsystem<UUWBiomeSubsystem>())
		{
			BiomeSub->UnregisterBiome(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}

bool AUWBiomeVolume::ContainsLocation(const FVector& InLocation) const
{
	return ComputeSignedDistanceToSurface(InLocation) <= 0.0f;
}

float AUWBiomeVolume::GetBlendWeight(const FVector& InLocation) const
{
	const float SignedDist = ComputeSignedDistanceToSurface(InLocation);

	if (SignedDist > 0.0f)
	{
		// Outside the volume
		return 0.0f;
	}

	if (BlendDistance <= 0.0f)
	{
		// No blend zone — binary inside/outside
		return 1.0f;
	}

	// SignedDist is negative (inside), so -SignedDist is the distance from the surface inward.
	// When -SignedDist >= BlendDistance, we're fully inside (weight = 1.0).
	// When -SignedDist is 0, we're at the surface (weight = 0.0, transitioning).
	const float DepthInside = -SignedDist;
	const float Alpha = FMath::Clamp(DepthInside / BlendDistance, 0.0f, 1.0f);

	// Use smoothstep for a perceptually smoother transition
	return FMath::SmoothStep(0.0f, 1.0f, Alpha);
}

FGameplayTag AUWBiomeVolume::GetBiomeTag() const
{
	if (BiomeData)
	{
		return BiomeData->BiomeTag;
	}
	return FGameplayTag();
}

float AUWBiomeVolume::ComputeSignedDistanceToSurface(const FVector& InLocation) const
{
	if (!BiomeExtent)
	{
		return TNumericLimits<float>::Max();
	}

	// Transform world location into the box's local space
	const FTransform& BoxTransform = BiomeExtent->GetComponentTransform();
	const FVector LocalPoint = BoxTransform.InverseTransformPosition(InLocation);

	// The box extent is in local space (half-dimensions)
	const FVector HalfExtent = BiomeExtent->GetUnscaledBoxExtent();

	// Compute signed distance from point to axis-aligned box in local space.
	// For each axis, the distance outside is max(|local| - halfExtent, 0).
	// The distance inside is -min(halfExtent - |local|) across all axes.
	const FVector AbsLocal(FMath::Abs(LocalPoint.X), FMath::Abs(LocalPoint.Y), FMath::Abs(LocalPoint.Z));
	const FVector Diff = AbsLocal - HalfExtent;

	if (Diff.X <= 0.0f && Diff.Y <= 0.0f && Diff.Z <= 0.0f)
	{
		// Inside: signed distance is the negative of the smallest penetration depth
		// (i.e. the distance to the nearest face)
		return FMath::Max3(Diff.X, Diff.Y, Diff.Z);
	}

	// Outside: Euclidean distance to the closest point on the box surface
	const FVector Clamped(FMath::Max(Diff.X, 0.0f), FMath::Max(Diff.Y, 0.0f), FMath::Max(Diff.Z, 0.0f));
	return Clamped.Size();
}
