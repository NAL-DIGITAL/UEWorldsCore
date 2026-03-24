// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWAudioReactiveComponent.h"
#include "Components/LightComponent.h"
#include "Components/MeshComponent.h"
#include "Curves/CurveFloat.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UWObjects.h"

UUWAudioReactiveComponent::UUWAudioReactiveComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	bAutoActivate = true;
}

// ==========================================================================
// Lifecycle
// ==========================================================================

void UUWAudioReactiveComponent::BeginPlay()
{
	Super::BeginPlay();

	// Capture the base transform of the owning actor
	if (AActor* Owner = GetOwner())
	{
		BaseLocation = Owner->GetActorLocation();
		BaseScale = Owner->GetActorScale3D();
	}

	// Cache components from the owner
	CacheOwnerComponents();

	// Resolve the analyzer soft reference
	ResolveAnalyzer();
}

void UUWAudioReactiveComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bEnabled)
	{
		return;
	}

	// Lazy resolve: if the analyzer was set but not yet loaded
	if (!ResolvedAnalyzer && !SourceAnalyzer.IsNull())
	{
		ResolveAnalyzer();
	}

	if (!ResolvedAnalyzer || !ResolvedAnalyzer->IsPlaying())
	{
		// When analyzer stops, smoothly return to base state
		if (CurrentReactiveValue > 0.001f)
		{
			const float DecayedValue = FMath::FInterpTo(CurrentReactiveValue, 0.0f, DeltaTime, InterpolationSpeed);
			ApplyResponse(DeltaTime, DecayedValue);
			CurrentReactiveValue = DecayedValue;
		}
		return;
	}

	// Read the requested channel level
	float RawLevel = ResolvedAnalyzer->GetChannelLevel(ReactToChannel);

	// Apply response curve remapping if set
	if (ResponseCurve)
	{
		RawLevel = ResponseCurve->GetFloatValue(RawLevel);
		RawLevel = FMath::Clamp(RawLevel, 0.0f, 1.0f);
	}

	// Smooth the value
	CurrentReactiveValue = FMath::FInterpTo(CurrentReactiveValue, RawLevel, DeltaTime, InterpolationSpeed);

	// Apply all responses
	ApplyResponse(DeltaTime, CurrentReactiveValue);
}

// ==========================================================================
// Setup
// ==========================================================================

void UUWAudioReactiveComponent::SetSourceAnalyzer(AUWAudioAnalyzer* NewAnalyzer)
{
	ResolvedAnalyzer = NewAnalyzer;
	if (NewAnalyzer)
	{
		SourceAnalyzer = NewAnalyzer;
	}
}

void UUWAudioReactiveComponent::ResolveAnalyzer()
{
	if (SourceAnalyzer.IsNull())
	{
		return;
	}

	ResolvedAnalyzer = SourceAnalyzer.Get();

	if (!ResolvedAnalyzer)
	{
		// Try to load synchronously (soft reference might not be loaded yet)
		ResolvedAnalyzer = SourceAnalyzer.LoadSynchronous();
	}

	if (ResolvedAnalyzer)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("AudioReactiveComponent on %s: Resolved analyzer %s."),
			*GetOwner()->GetName(), *ResolvedAnalyzer->GetName());
	}
	else
	{
		UE_LOG(LogUWObjects, Warning, TEXT("AudioReactiveComponent on %s: Failed to resolve analyzer."),
			GetOwner() ? *GetOwner()->GetName() : TEXT("NULL"));
	}
}

void UUWAudioReactiveComponent::CacheOwnerComponents()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Cache light component (if any)
	CachedLight = Owner->FindComponentByClass<ULightComponent>();
	if (CachedLight)
	{
		BaseLightIntensity = CachedLight->Intensity;
	}

	// Cache mesh component and create dynamic material for emissive response
	CachedMesh = Owner->FindComponentByClass<UMeshComponent>();
	if (CachedMesh && EmissiveResponse > 0.0f)
	{
		// Create a dynamic material instance from the first material slot
		UMaterialInterface* BaseMaterial = CachedMesh->GetMaterial(0);
		if (BaseMaterial)
		{
			DynamicMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
			CachedMesh->SetMaterial(0, DynamicMaterial);
		}
	}
}

// ==========================================================================
// Response Application
// ==========================================================================

void UUWAudioReactiveComponent::ApplyResponse(float DeltaTime, float AudioLevel)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// ---- Scale Response ----
	if (!ScaleResponse.IsNearlyZero())
	{
		const FVector TargetScale = BaseScale * (FVector::OneVector + ScaleResponse * AudioLevel);
		const FVector CurrentScale = Owner->GetActorScale3D();
		const FVector NewScale = FMath::VInterpTo(CurrentScale, TargetScale, DeltaTime, InterpolationSpeed);
		Owner->SetActorScale3D(NewScale);
	}

	// ---- Location Response (oscillation around base) ----
	if (!LocationResponse.IsNearlyZero())
	{
		const FVector Offset = LocationResponse * AudioLevel;
		const FVector TargetLocation = BaseLocation + Offset;
		const FVector CurrentLocation = Owner->GetActorLocation();
		const FVector NewLocation = FMath::VInterpTo(CurrentLocation, TargetLocation, DeltaTime, InterpolationSpeed);
		Owner->SetActorLocation(NewLocation);
	}

	// ---- Rotation Response ----
	if (!RotationResponse.IsNearlyZero())
	{
		const FRotator DeltaRotation = RotationResponse * AudioLevel * DeltaTime;
		Owner->AddActorWorldRotation(DeltaRotation);
	}

	// ---- Emissive Material Response ----
	if (EmissiveResponse > 0.0f && DynamicMaterial)
	{
		const float EmissiveValue = EmissiveResponse * AudioLevel;
		DynamicMaterial->SetScalarParameterValue(EmissiveParameterName, EmissiveValue);
	}

	// ---- Light Intensity Response ----
	if (LightIntensityResponse > 0.0f && CachedLight)
	{
		const float TargetIntensity = BaseLightIntensity + (LightIntensityResponse * AudioLevel * BaseLightIntensity);
		const float CurrentIntensity = CachedLight->Intensity;
		const float NewIntensity = FMath::FInterpTo(CurrentIntensity, TargetIntensity, DeltaTime, InterpolationSpeed);
		CachedLight->SetIntensity(NewIntensity);
	}
}
