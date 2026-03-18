// Copyright NALWorlds Team. All Rights Reserved.

#include "Horror/UWDarknessDetectionComponent.h"
#include "Horror/UWSanityComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/LightComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/OverlapResult.h"
#include "Components/LocalLightComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UWGameplay.h"

UUWDarknessDetectionComponent::UUWDarknessDetectionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(false);
}

void UUWDarknessDetectionComponent::BeginPlay()
{
	Super::BeginPlay();

	// Start periodic update timer
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			UpdateTimerHandle,
			this,
			&UUWDarknessDetectionComponent::UpdateLightLevel,
			UpdateInterval,
			true // looping
		);
	}
}

void UUWDarknessDetectionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UpdateTimerHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void UUWDarknessDetectionComponent::UpdateLightLevel()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	float TotalLight = 0.0f;

	// Step 1: Check sky visibility (contributes up to 0.5 base light)
	TotalLight += CheckSkyVisibility();

	// Step 2: Find nearby light sources via sphere overlap
	const FVector OwnerLocation = Owner->GetActorLocation();

	// Use OverlapMultiByChannel to find actors with light components
	TArray<FOverlapResult> OverlapResults;
	FCollisionShape SphereShape;
	SphereShape.SetSphere(TraceDistance);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Owner);

	World->OverlapMultiByChannel(
		OverlapResults,
		OwnerLocation,
		FQuat::Identity,
		ECC_Visibility,
		SphereShape,
		QueryParams
	);

	// Collect unique actors from overlaps, then check for light components
	TSet<AActor*> ProcessedActors;
	for (const FOverlapResult& Result : OverlapResults)
	{
		AActor* OverlapActor = Result.GetActor();
		if (!OverlapActor || ProcessedActors.Contains(OverlapActor))
		{
			continue;
		}
		ProcessedActors.Add(OverlapActor);

		// Check for point light components
		TArray<UPointLightComponent*> PointLights;
		OverlapActor->GetComponents<UPointLightComponent>(PointLights);
		for (const UPointLightComponent* PointLight : PointLights)
		{
			if (PointLight && PointLight->IsVisible())
			{
				TotalLight += CalculateLightContribution(PointLight);
			}
		}

		// Check for spot light components
		TArray<USpotLightComponent*> SpotLights;
		OverlapActor->GetComponents<USpotLightComponent>(SpotLights);
		for (const USpotLightComponent* SpotLight : SpotLights)
		{
			if (SpotLight && SpotLight->IsVisible())
			{
				TotalLight += CalculateLightContribution(SpotLight);
			}
		}
	}

	// Step 3: Clamp to 0-1 range
	CurrentLightLevel = FMath::Clamp(TotalLight, 0.0f, 1.0f);

	// Step 4: Determine darkness state
	const bool bWasInDarkness = bIsInDarkness;
	bIsInDarkness = CurrentLightLevel < DarknessThreshold;

	// Step 5: Update sanity component if darkness state changed
	if (bWasInDarkness != bIsInDarkness)
	{
		OnDarknessChanged.Broadcast(bIsInDarkness, CurrentLightLevel);

		// Feed into the sanity system
		if (UUWSanityComponent* SanityComp = Owner->FindComponentByClass<UUWSanityComponent>())
		{
			SanityComp->SetInDarkness(bIsInDarkness);
		}

		UE_LOG(LogUWGameplay, Verbose, TEXT("DarknessDetection [%s]: %s (LightLevel: %.3f, Threshold: %.3f)"),
			*Owner->GetName(),
			bIsInDarkness ? TEXT("Entered darkness") : TEXT("Left darkness"),
			CurrentLightLevel, DarknessThreshold);
	}
}

float UUWDarknessDetectionComponent::CalculateLightContribution(const ULightComponent* Light) const
{
	if (!Light)
	{
		return 0.0f;
	}

	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return 0.0f;
	}

	const FVector OwnerLocation = Owner->GetActorLocation();
	const FVector LightLocation = Light->GetComponentLocation();
	const float Distance = FVector::Dist(OwnerLocation, LightLocation);
	const float AttenuationRadius = Cast<ULocalLightComponent>(Light) ? Cast<ULocalLightComponent>(Light)->AttenuationRadius : 1000.0f;

	// Outside attenuation radius — no contribution
	if (Distance >= AttenuationRadius || AttenuationRadius <= 0.0f)
	{
		return 0.0f;
	}

	// Calculate distance-based attenuation (inverse-square falloff, UE-style)
	const float DistanceRatio = Distance / AttenuationRadius;
	// UE uses a smooth falloff: (1 - (d/r)^2)^2
	const float DistanceSq = DistanceRatio * DistanceRatio;
	const float Falloff = FMath::Square(FMath::Max(0.0f, 1.0f - DistanceSq));

	// Factor in light intensity (normalized — typical UE lights are 1-10 cd, we normalize at 5000 lux)
	const float Intensity = Light->Intensity;
	const float NormalizedIntensity = FMath::Clamp(Intensity / 5000.0f, 0.0f, 1.0f);

	// For spot lights, check if we're within the cone
	if (const USpotLightComponent* SpotLight = Cast<USpotLightComponent>(Light))
	{
		const FVector LightDirection = Light->GetForwardVector();
		const FVector ToOwner = (OwnerLocation - LightLocation).GetSafeNormal();
		const float DotProduct = FVector::DotProduct(LightDirection, ToOwner);
		const float ConeAngle = FMath::Cos(FMath::DegreesToRadians(SpotLight->OuterConeAngle));

		// Outside the cone — no contribution
		if (DotProduct < ConeAngle)
		{
			return 0.0f;
		}

		// Smooth inner/outer cone falloff
		const float InnerConeAngle = FMath::Cos(FMath::DegreesToRadians(SpotLight->InnerConeAngle));
		if (DotProduct < InnerConeAngle && InnerConeAngle > ConeAngle)
		{
			const float ConeFalloff = (DotProduct - ConeAngle) / (InnerConeAngle - ConeAngle);
			return Falloff * NormalizedIntensity * FMath::Clamp(ConeFalloff, 0.0f, 1.0f);
		}
	}

	return Falloff * NormalizedIntensity;
}

float UUWDarknessDetectionComponent::CheckSkyVisibility() const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return 0.0f;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0f;
	}

	const FVector OwnerLocation = Owner->GetActorLocation();
	int32 UnblockedTraces = 0;

	FCollisionQueryParams TraceParams;
	TraceParams.AddIgnoredActor(Owner);

	// Generate hemispherical trace directions (upper hemisphere)
	for (int32 i = 0; i < NumTraceDirections; ++i)
	{
		// Distribute directions evenly over the upper hemisphere
		// Using golden angle spiral for even distribution
		const float GoldenAngle = PI * (3.0f - FMath::Sqrt(5.0f));
		const float Theta = GoldenAngle * i;
		// Only upper hemisphere: Y from 0 to 1 (elevation from horizon to zenith)
		const float Y = static_cast<float>(i + 1) / static_cast<float>(NumTraceDirections + 1);
		const float SinPhi = FMath::Sqrt(1.0f - Y * Y);

		FVector Direction;
		Direction.X = FMath::Cos(Theta) * SinPhi;
		Direction.Y = FMath::Sin(Theta) * SinPhi;
		Direction.Z = Y; // Always positive — upper hemisphere

		const FVector TraceEnd = OwnerLocation + Direction * SkyTraceDistance;

		FHitResult Hit;
		const bool bHit = World->LineTraceSingleByChannel(
			Hit,
			OwnerLocation,
			TraceEnd,
			ECC_Visibility,
			TraceParams
		);

		if (!bHit)
		{
			++UnblockedTraces;
		}
	}

	// Sky visibility contributes up to 0.5 of total light level
	const float SkyFraction = static_cast<float>(UnblockedTraces) / static_cast<float>(FMath::Max(1, NumTraceDirections));
	return SkyFraction * 0.5f;
}
