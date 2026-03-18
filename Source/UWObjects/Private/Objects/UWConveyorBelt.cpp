// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWConveyorBelt.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UWObjects.h"

AUWConveyorBelt::AUWConveyorBelt()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	NetworkOptimizationComponent = CreateDefaultSubobject<UUWNetworkOptimizationComponent>(TEXT("NetworkOptimization"));
	NetworkOptimizationComponent->NetworkPreset = EUWNetworkPreset::LowFrequency;

	BeltMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeltMesh"));
	BeltMesh->SetupAttachment(Root);
	BeltMesh->SetCollisionProfileName(TEXT("BlockAll"));

	ConveyorVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("ConveyorVolume"));
	ConveyorVolume->SetupAttachment(Root);
	ConveyorVolume->SetBoxExtent(FVector(200.0f, 100.0f, 30.0f));
	ConveyorVolume->SetRelativeLocation(FVector(0.0f, 0.0f, 35.0f));
	ConveyorVolume->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	ConveyorVolume->SetGenerateOverlapEvents(true);
}

void AUWConveyorBelt::BeginPlay()
{
	Super::BeginPlay();

	// Cache defaults for reset
	bDefaultActive = bIsConveyorActive;
	DefaultSpeed = Speed;
	DefaultDirection = ConveyorDirection;
}

void AUWConveyorBelt::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bIsConveyorActive || IsDisabled() || !IsActive())
	{
		return;
	}

	ApplyConveyorForces(DeltaTime);
}

void AUWConveyorBelt::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWConveyorBelt, bIsConveyorActive);
}

void AUWConveyorBelt::OnRep_IsConveyorActive()
{
	if (bIsConveyorActive)
	{
		OnConveyorActivated.Broadcast(this);
	}
	else
	{
		OnConveyorDeactivated.Broadcast(this);
	}
}

FVector AUWConveyorBelt::GetWorldConveyorDirection() const
{
	// Transform local conveyor direction to world space
	const FVector NormalizedDir = ConveyorDirection.GetSafeNormal();
	return GetActorTransform().TransformVectorNoScale(NormalizedDir);
}

void AUWConveyorBelt::SetConveyorActive(bool bNewActive)
{
	if (bIsConveyorActive == bNewActive)
	{
		return;
	}

	bIsConveyorActive = bNewActive;

	if (bIsConveyorActive)
	{
		OnConveyorActivated.Broadcast(this);
		K2_OnConveyorActivated();

		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("ConveyorActivated"));
		Payload.bBoolValue = true;
		Payload.RelatedActor = this;
		SendSignal(FName(TEXT("ConveyorActivated")), Payload);
	}
	else
	{
		OnConveyorDeactivated.Broadcast(this);
		K2_OnConveyorDeactivated();

		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("ConveyorDeactivated"));
		Payload.bBoolValue = false;
		Payload.RelatedActor = this;
		SendSignal(FName(TEXT("ConveyorDeactivated")), Payload);
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("ConveyorBelt %s: %s"),
		*GetName(), bIsConveyorActive ? TEXT("Activated") : TEXT("Deactivated"));
}

void AUWConveyorBelt::SetSpeed(float NewSpeed)
{
	Speed = FMath::Max(0.0f, NewSpeed);
}

void AUWConveyorBelt::ReverseDirection()
{
	ConveyorDirection = -ConveyorDirection;

	UE_LOG(LogUWObjects, Verbose, TEXT("ConveyorBelt %s: Direction reversed to %s"),
		*GetName(), *ConveyorDirection.ToString());
}

void AUWConveyorBelt::ApplyConveyorForces(float DeltaTime)
{
	if (!ConveyorVolume)
	{
		return;
	}

	TArray<AActor*> OverlappingActors;
	ConveyorVolume->GetOverlappingActors(OverlappingActors);

	const FVector WorldDirection = GetWorldConveyorDirection();
	const FVector MoveDelta = WorldDirection * Speed * DeltaTime;

	for (AActor* Actor : OverlappingActors)
	{
		if (!Actor || Actor == this)
		{
			continue;
		}

		// Try character movement first
		ACharacter* Character = Cast<ACharacter>(Actor);
		if (Character && bAffectCharacters)
		{
			if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
			{
				// Add velocity directly to the character's movement
				MoveComp->AddInputVector(WorldDirection * Speed / MoveComp->GetMaxSpeed(), false);
			}
			continue;
		}

		// Try physics bodies
		if (bAffectPhysics)
		{
			UPrimitiveComponent* PrimComp = Cast<UPrimitiveComponent>(Actor->GetRootComponent());
			if (PrimComp && PrimComp->IsSimulatingPhysics())
			{
				// Apply force proportional to speed and mass
				const float Mass = PrimComp->GetMass();
				const FVector Force = WorldDirection * Speed * Mass;
				PrimComp->AddForce(Force);
			}
			else if (PrimComp && PrimComp->Mobility == EComponentMobility::Movable)
			{
				// For movable non-physics actors, translate directly
				Actor->AddActorWorldOffset(MoveDelta, true, nullptr, ETeleportType::None);
			}
		}
	}
}

void AUWConveyorBelt::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Activate")) || SignalName == FName(TEXT("SetActive")))
	{
		SetConveyorActive(Payload.bBoolValue);
	}
	else if (SignalName == FName(TEXT("TurnOn")))
	{
		SetConveyorActive(true);
	}
	else if (SignalName == FName(TEXT("TurnOff")))
	{
		SetConveyorActive(false);
	}
	else if (SignalName == FName(TEXT("Reverse")))
	{
		ReverseDirection();
	}
	else if (SignalName == FName(TEXT("SetSpeed")))
	{
		SetSpeed(Payload.Value);
	}
}

void AUWConveyorBelt::Reset()
{
	Super::Reset();

	bIsConveyorActive = bDefaultActive;
	Speed = DefaultSpeed;
	ConveyorDirection = DefaultDirection;
}
