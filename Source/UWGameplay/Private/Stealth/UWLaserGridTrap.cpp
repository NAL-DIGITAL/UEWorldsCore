// Copyright NALWorlds Team. All Rights Reserved.

#include "Stealth/UWLaserGridTrap.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Character.h"
#include "Engine/DamageEvents.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "UWGameplay.h"

AUWLaserGridTrap::AUWLaserGridTrap()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	FrameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FrameMesh"));
	RootComponent = FrameMesh;
	FrameMesh->SetCollisionProfileName(TEXT("BlockAll"));

	GridVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("GridVolume"));
	GridVolume->SetupAttachment(FrameMesh);
	GridVolume->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	GridVolume->SetGenerateOverlapEvents(true);
}

void AUWLaserGridTrap::BeginPlay()
{
	Super::BeginPlay();

	UpdateGridVolume();

	// Initialize beam offsets
	BeamOffsets.SetNum(BeamCount);
	for (int32 i = 0; i < BeamCount; ++i)
	{
		BeamOffsets[i] = 0.0f;
	}
}

void AUWLaserGridTrap::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bIsActiveGrid)
	{
		return;
	}

	if (bMovingBeams)
	{
		UpdateBeamMovement(DeltaTime);
	}

	if (HasAuthority())
	{
		CheckBeamIntersections();
	}
}

void AUWLaserGridTrap::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWLaserGridTrap, bIsActiveGrid);
	DOREPLIFETIME(AUWLaserGridTrap, BrokenBeamIndices);
}

bool AUWLaserGridTrap::IsBeamBroken(int32 BeamIndex) const
{
	return BrokenBeamIndices.Contains(BeamIndex);
}

void AUWLaserGridTrap::ActivateGrid()
{
	if (!HasAuthority())
	{
		return;
	}

	bIsActiveGrid = true;
	BrokenBeamIndices.Empty();

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("GridActivated"));
	Payload.bBoolValue = true;
	SendSignal(FName(TEXT("GridActivated")), Payload);

	UE_LOG(LogUWGameplay, Verbose, TEXT("LaserGridTrap %s: Grid activated"), *GetName());
}

void AUWLaserGridTrap::DeactivateGrid()
{
	if (!HasAuthority())
	{
		return;
	}

	bIsActiveGrid = false;

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("GridDeactivated"));
	Payload.bBoolValue = false;
	SendSignal(FName(TEXT("GridDeactivated")), Payload);

	UE_LOG(LogUWGameplay, Verbose, TEXT("LaserGridTrap %s: Grid deactivated"), *GetName());
}

void AUWLaserGridTrap::GetBeamPositions(TArray<FVector>& OutStartPositions, TArray<FVector>& OutEndPositions) const
{
	OutStartPositions.Empty(BeamCount);
	OutEndPositions.Empty(BeamCount);

	if (BeamCount <= 0)
	{
		return;
	}

	const FVector ActorLoc = GetActorLocation();
	const FVector RightDir = GetActorRightVector();
	const FVector UpDir = GetActorUpVector();
	const FVector ForwardDir = GetActorForwardVector();

	const float Spacing = GetEffectiveBeamSpacing();
	const float TotalBeamHeight = Spacing * (BeamCount - 1);
	const float StartHeight = -TotalBeamHeight * 0.5f;
	const float HalfWidth = GridWidth * 0.5f;

	for (int32 i = 0; i < BeamCount; ++i)
	{
		float HeightOffset = StartHeight + Spacing * static_cast<float>(i);

		// Add movement offset if moving
		if (bMovingBeams && BeamOffsets.IsValidIndex(i))
		{
			HeightOffset += BeamOffsets[i];
		}

		const FVector BeamCenter = ActorLoc + UpDir * HeightOffset;
		const FVector Start = BeamCenter - RightDir * HalfWidth;
		const FVector End = BeamCenter + RightDir * HalfWidth;

		OutStartPositions.Add(Start);
		OutEndPositions.Add(End);
	}
}

void AUWLaserGridTrap::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Activate")))
	{
		ActivateGrid();
	}
	else if (SignalName == FName(TEXT("Deactivate")))
	{
		DeactivateGrid();
	}
}

void AUWLaserGridTrap::Reset()
{
	Super::Reset();

	bIsActiveGrid = true;
	BrokenBeamIndices.Empty();
	MovementTime = 0.0f;

	for (float& Offset : BeamOffsets)
	{
		Offset = 0.0f;
	}
}

void AUWLaserGridTrap::OnRep_bIsActiveGrid()
{
	// Clients can update visual state here (e.g., toggle Niagara beams)
}

float AUWLaserGridTrap::GetEffectiveBeamSpacing() const
{
	if (BeamSpacing > 0.0f)
	{
		return BeamSpacing;
	}

	// Auto-calculate: distribute beams evenly across grid height
	if (BeamCount <= 1)
	{
		return 0.0f;
	}

	return GridHeight / static_cast<float>(BeamCount - 1);
}

void AUWLaserGridTrap::UpdateBeamMovement(float DeltaTime)
{
	MovementTime += DeltaTime;

	if (BeamOffsets.Num() != BeamCount)
	{
		BeamOffsets.SetNum(BeamCount);
	}

	const float Spacing = GetEffectiveBeamSpacing();
	const float MaxOffset = Spacing * 0.4f; // Beams move within 40% of their spacing

	for (int32 i = 0; i < BeamCount; ++i)
	{
		switch (MovementPattern)
		{
		case EUWLaserMovementPattern::Vertical:
			BeamOffsets[i] = FMath::Sin(MovementTime * MovementSpeed * 0.01f + static_cast<float>(i) * 0.5f) * MaxOffset;
			break;

		case EUWLaserMovementPattern::Horizontal:
			// For horizontal we don't shift vertically, but this is handled in GetBeamPositions
			BeamOffsets[i] = FMath::Sin(MovementTime * MovementSpeed * 0.01f + static_cast<float>(i) * 0.5f) * MaxOffset;
			break;

		case EUWLaserMovementPattern::Wave:
			BeamOffsets[i] = FMath::Sin(MovementTime * MovementSpeed * 0.01f + static_cast<float>(i) * PI / static_cast<float>(BeamCount)) * MaxOffset;
			break;

		case EUWLaserMovementPattern::Random:
			// Perlin-like random using sin with prime multipliers
			BeamOffsets[i] = FMath::Sin(MovementTime * MovementSpeed * 0.008f * (1.0f + static_cast<float>(i) * 0.3f)) * MaxOffset;
			break;

		case EUWLaserMovementPattern::None:
		default:
			BeamOffsets[i] = 0.0f;
			break;
		}
	}
}

void AUWLaserGridTrap::CheckBeamIntersections()
{
	TArray<FVector> StartPositions;
	TArray<FVector> EndPositions;
	GetBeamPositions(StartPositions, EndPositions);

	for (int32 i = 0; i < StartPositions.Num(); ++i)
	{
		if (IsBeamBroken(i))
		{
			continue; // Already triggered
		}

		AActor* HitActor = CheckSingleBeam(i, StartPositions[i], EndPositions[i]);
		if (HitActor)
		{
			BrokenBeamIndices.AddUnique(i);

			if (DamageOnTouch > 0.0f)
			{
				ApplyBeamDamage(HitActor, GetWorld()->GetDeltaSeconds());
			}

			SendBeamBrokenAlert(i, HitActor);

			OnBeamBroken.Broadcast(this, HitActor);
			K2_OnBeamBroken(i, HitActor);
			OnGridTriggered.Broadcast(this, HitActor);

			UE_LOG(LogUWGameplay, Verbose, TEXT("LaserGridTrap %s: Beam %d broken by %s"),
				*GetName(), i, *HitActor->GetName());
		}
	}
}

AActor* AUWLaserGridTrap::CheckSingleBeam(int32 BeamIndex, FVector BeamStart, FVector BeamEnd) const
{
	if (!GetWorld())
	{
		return nullptr;
	}

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	// Use a sphere trace along the beam to account for beam thickness
	FHitResult Hit;
	const float TraceRadius = BeamThickness * 0.5f;

	if (GetWorld()->SweepSingleByChannel(Hit, BeamStart, BeamEnd, FQuat::Identity,
		ECC_Pawn, FCollisionShape::MakeSphere(TraceRadius), QueryParams))
	{
		AActor* HitActor = Hit.GetActor();
		if (IsValid(HitActor) && Cast<ACharacter>(HitActor))
		{
			return HitActor;
		}
	}

	return nullptr;
}

void AUWLaserGridTrap::ApplyBeamDamage(AActor* Actor, float DeltaTime)
{
	if (!Actor || DamageOnTouch <= 0.0f)
	{
		return;
	}

	FDamageEvent DamageEvent;
	// Pass GetInstigatorController() so kill credit (and friendly-fire / team
	// checks) attribute the damage to whoever placed the trap rather than to
	// nobody. Falls back to nullptr — TakeDamage tolerates that.
	Actor->TakeDamage(DamageOnTouch, DamageEvent, GetInstigatorController(), this);
}

void AUWLaserGridTrap::SendBeamBrokenAlert(int32 BeamIndex, AActor* Actor)
{
	if (!bAlertOnBreak)
	{
		return;
	}

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("BeamBroken"));
	Payload.bBoolValue = true;
	Payload.Value = static_cast<float>(BeamIndex);
	Payload.RelatedActor = Actor;
	Payload.Location = Actor->GetActorLocation();
	SendSignal(FName(TEXT("BeamBroken")), Payload);
}

void AUWLaserGridTrap::UpdateGridVolume()
{
	if (GridVolume)
	{
		GridVolume->SetBoxExtent(FVector(BeamThickness * 2.0f, GridWidth * 0.5f, GridHeight * 0.5f));
	}
}
