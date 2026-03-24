// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWLaserEmitter.h"
#include "Objects/UWLaserMirror.h"
#include "Components/StaticMeshComponent.h"
#include "Net/UnrealNetwork.h"
#include "Engine/DamageEvents.h"
#include "UWObjects.h"

AUWLaserEmitter::AUWLaserEmitter()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	MinTrustRank = 3;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	NetworkOptimizationComponent = CreateDefaultSubobject<UUWNetworkOptimizationComponent>(TEXT("NetworkOptimization"));
	NetworkOptimizationComponent->NetworkPreset = EUWNetworkPreset::MediumFrequency;

	EmitterMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EmitterMesh"));
	EmitterMesh->SetupAttachment(Root);
	EmitterMesh->SetCollisionProfileName(TEXT("BlockAll"));
}

void AUWLaserEmitter::BeginPlay()
{
	Super::BeginPlay();

	bDefaultActive = bIsEmitterActive;
}

void AUWLaserEmitter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bIsEmitterActive || IsDisabled() || !IsActive())
	{
		// Clear beam data when inactive
		BeamSegments.Empty();
		BeamEndPoint = GetActorLocation();
		BeamHitActor.Reset();
		return;
	}

	UpdateBeamTrace(DeltaTime);
}

void AUWLaserEmitter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWLaserEmitter, bIsEmitterActive);
}

void AUWLaserEmitter::OnRep_IsEmitterActive()
{
	if (!bIsEmitterActive)
	{
		BeamSegments.Empty();
		BeamEndPoint = GetActorLocation();
		BeamHitActor.Reset();
	}
}

void AUWLaserEmitter::SetEmitterActive(bool bNewActive)
{
	if (bIsEmitterActive == bNewActive)
	{
		return;
	}

	bIsEmitterActive = bNewActive;

	if (!bIsEmitterActive)
	{
		BeamSegments.Empty();
		BeamEndPoint = GetActorLocation();
		BeamHitActor.Reset();
	}

	FUWSignalPayload Payload;
	Payload.SignalName = bIsEmitterActive ? FName(TEXT("LaserOn")) : FName(TEXT("LaserOff"));
	Payload.bBoolValue = bIsEmitterActive;
	Payload.RelatedActor = this;
	SendSignal(Payload.SignalName, Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("LaserEmitter %s: %s"),
		*GetName(), bIsEmitterActive ? TEXT("Activated") : TEXT("Deactivated"));
}

void AUWLaserEmitter::SetBeamDirection(FVector NewDirection)
{
	BeamDirection = NewDirection.GetSafeNormal();
	if (BeamDirection.IsNearlyZero())
	{
		BeamDirection = FVector(1.0f, 0.0f, 0.0f);
	}
}

AActor* AUWLaserEmitter::GetBeamHitActor() const
{
	return BeamHitActor.Get();
}

void AUWLaserEmitter::UpdateBeamTrace(float DeltaTime)
{
	if (!GetWorld())
	{
		return;
	}

	BeamSegments.Empty();
	BeamHitActor.Reset();

	// Compute world-space beam start and direction
	const FVector BeamStart = GetActorLocation();
	const FVector WorldDirection = GetActorTransform().TransformVectorNoScale(BeamDirection.GetSafeNormal());

	// Add the start point
	BeamSegments.Add(BeamStart);

	FVector CurrentOrigin = BeamStart;
	FVector CurrentDirection = WorldDirection;
	float RemainingLength = MaxBeamLength;
	AActor* FinalHitActor = nullptr;
	int32 ReflectionCount = 0;

	// Clear all mirrors' laser-hit state first
	// We'll re-mark them as we trace
	TArray<AUWLaserMirror*> HitMirrors;

	while (RemainingLength > 0.0f && ReflectionCount <= MaxReflections)
	{
		FHitResult HitResult;
		FCollisionQueryParams QueryParams;
		QueryParams.AddIgnoredActor(this);
		// Ignore mirrors already reflected off to prevent self-hits
		for (AUWLaserMirror* Mirror : HitMirrors)
		{
			QueryParams.AddIgnoredActor(Mirror);
		}

		const FVector TraceEnd = CurrentOrigin + CurrentDirection * RemainingLength;

		const bool bHit = GetWorld()->LineTraceSingleByChannel(
			HitResult,
			CurrentOrigin,
			TraceEnd,
			ECC_Visibility,
			QueryParams
		);

		if (bHit)
		{
			// Add the hit point as a segment endpoint
			BeamSegments.Add(HitResult.ImpactPoint);

			// Check if we hit a mirror
			AUWLaserMirror* Mirror = Cast<AUWLaserMirror>(HitResult.GetActor());
			if (Mirror)
			{
				// Mark mirror as hit
				Mirror->SetLaserHit(true);
				HitMirrors.Add(Mirror);

				// Calculate reflected direction
				const FVector ReflectedDirection = Mirror->GetReflectionDirection(CurrentDirection);

				if (ReflectedDirection.IsNearlyZero())
				{
					// Mirror absorbed the beam
					BeamEndPoint = HitResult.ImpactPoint;
					break;
				}

				// Update for next iteration
				RemainingLength -= HitResult.Distance;
				CurrentOrigin = HitResult.ImpactPoint + ReflectedDirection * 1.0f; // Small offset to avoid self-hit
				CurrentDirection = ReflectedDirection;
				ReflectionCount++;
				continue;
			}

			// Hit a non-mirror actor
			FinalHitActor = HitResult.GetActor();
			BeamEndPoint = HitResult.ImpactPoint;

			// Fire hit event
			if (FinalHitActor)
			{
				OnBeamHit.Broadcast(this, FinalHitActor);
				K2_OnBeamHit(FinalHitActor);

				// Apply damage if configured
				if (DamagePerSecond > 0.0f)
				{
					ApplyBeamDamage(FinalHitActor, DeltaTime);
				}
			}

			// Fire blocked event (hit a wall/solid)
			OnBeamBlocked.Broadcast(this);
			K2_OnBeamBlocked();
			break;
		}
		else
		{
			// Beam reaches max length without hitting anything
			BeamSegments.Add(TraceEnd);
			BeamEndPoint = TraceEnd;
			break;
		}
	}

	BeamHitActor = FinalHitActor;

	// Notify blueprint of updated beam segments for visual rendering
	K2_OnBeamUpdated(BeamSegments);
}

void AUWLaserEmitter::ApplyBeamDamage(AActor* HitActor, float DeltaTime)
{
	if (!HitActor || DamagePerSecond <= 0.0f)
	{
		return;
	}

	const float DamageThisTick = DamagePerSecond * DeltaTime;

	FDamageEvent DamageEvent;
	HitActor->TakeDamage(DamageThisTick, DamageEvent, nullptr, this);
}

void AUWLaserEmitter::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Activate")) || SignalName == FName(TEXT("SetActive")))
	{
		SetEmitterActive(Payload.bBoolValue);
	}
	else if (SignalName == FName(TEXT("TurnOn")))
	{
		SetEmitterActive(true);
	}
	else if (SignalName == FName(TEXT("TurnOff")))
	{
		SetEmitterActive(false);
	}
	else if (SignalName == FName(TEXT("SetDirection")))
	{
		SetBeamDirection(Payload.Location);
	}
}

void AUWLaserEmitter::Reset()
{
	Super::Reset();

	bIsEmitterActive = bDefaultActive;
	BeamSegments.Empty();
	BeamEndPoint = GetActorLocation();
	BeamHitActor.Reset();
}
