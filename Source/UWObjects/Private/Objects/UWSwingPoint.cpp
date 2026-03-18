// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWSwingPoint.h"
#include "Components/SphereComponent.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UWObjects.h"

AUWSwingPoint::AUWSwingPoint()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	NetworkOptimizationComponent = CreateDefaultSubobject<UUWNetworkOptimizationComponent>(TEXT("NetworkOptimization"));
	NetworkOptimizationComponent->NetworkPreset = EUWNetworkPreset::LowFrequency;

	AttachPoint = CreateDefaultSubobject<USceneComponent>(TEXT("AttachPoint"));
	AttachPoint->SetupAttachment(Root);

	DetectionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("DetectionSphere"));
	DetectionSphere->SetupAttachment(Root);
	DetectionSphere->SetSphereRadius(500.0f);
	DetectionSphere->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	DetectionSphere->SetGenerateOverlapEvents(true);
}

void AUWSwingPoint::BeginPlay()
{
	Super::BeginPlay();
}

void AUWSwingPoint::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWSwingPoint, bIsOccupied);
}

void AUWSwingPoint::OnRep_IsOccupied()
{
	// Client-side: visual state update (glow, particles, etc.)
}

APawn* AUWSwingPoint::GetAttachedPawn() const
{
	return AttachedPawn.Get();
}

bool AUWSwingPoint::TryAttach(APawn* InPawn)
{
	if (!InPawn)
	{
		return false;
	}

	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	// Already occupied
	if (bIsOccupied)
	{
		return false;
	}

	// Check distance to the swing point
	const FVector AttachWorldLocation = AttachPoint->GetComponentLocation() + AttachOffset;
	const float Distance = FVector::Distance(InPawn->GetActorLocation(), AttachWorldLocation);

	if (Distance > DetectionSphere->GetScaledSphereRadius())
	{
		return false;
	}

	// Attach the pawn
	AttachedPawn = InPawn;
	bIsOccupied = true;

	// Disable character movement so the pawn stays tethered
	ACharacter* Character = Cast<ACharacter>(InPawn);
	if (Character && Character->GetCharacterMovement())
	{
		Character->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		Character->GetCharacterMovement()->StopMovementImmediately();
	}

	// Move the pawn to the attach point offset below
	const FVector SwingHangPosition = AttachWorldLocation - FVector(0.0f, 0.0f, SwingRadius);
	InPawn->SetActorLocation(SwingHangPosition);

	// Fire events
	OnSwingAttached.Broadcast(this, InPawn);
	K2_OnSwingAttached(InPawn);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("SwingAttached"));
	Payload.bBoolValue = true;
	Payload.RelatedActor = InPawn;
	SendSignal(FName(TEXT("SwingAttached")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("SwingPoint %s: %s attached"),
		*GetName(), *InPawn->GetName());

	return true;
}

void AUWSwingPoint::Detach(APawn* InPawn)
{
	if (!InPawn)
	{
		return;
	}

	// Only detach the currently attached pawn
	if (AttachedPawn.Get() != InPawn)
	{
		return;
	}

	APawn* DetachingPawn = AttachedPawn.Get();
	AttachedPawn.Reset();
	bIsOccupied = false;

	// Launch the pawn in its facing direction at DetachSpeed
	ACharacter* Character = Cast<ACharacter>(DetachingPawn);
	if (Character && Character->GetCharacterMovement())
	{
		// Restore walking movement mode
		Character->GetCharacterMovement()->SetMovementMode(MOVE_Falling);

		// Launch in facing direction
		const FVector LaunchDirection = Character->GetActorForwardVector();
		const FVector LaunchVelocity = LaunchDirection * DetachSpeed + FVector(0.0f, 0.0f, DetachSpeed * 0.5f);
		Character->LaunchCharacter(LaunchVelocity, true, true);
	}

	// Fire events
	OnSwingDetached.Broadcast(this, DetachingPawn);
	K2_OnSwingDetached(DetachingPawn);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("SwingDetached"));
	Payload.bBoolValue = false;
	Payload.RelatedActor = DetachingPawn;
	SendSignal(FName(TEXT("SwingDetached")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("SwingPoint %s: %s detached with speed %.0f"),
		*GetName(), *DetachingPawn->GetName(), DetachSpeed);
}

void AUWSwingPoint::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("ForceDetach")))
	{
		if (APawn* Pawn = AttachedPawn.Get())
		{
			Detach(Pawn);
		}
	}
}

void AUWSwingPoint::Reset()
{
	Super::Reset();

	// Force detach if occupied
	if (APawn* Pawn = AttachedPawn.Get())
	{
		// Restore movement mode without launch
		ACharacter* Character = Cast<ACharacter>(Pawn);
		if (Character && Character->GetCharacterMovement())
		{
			Character->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		}
	}

	AttachedPawn.Reset();
	bIsOccupied = false;
}
