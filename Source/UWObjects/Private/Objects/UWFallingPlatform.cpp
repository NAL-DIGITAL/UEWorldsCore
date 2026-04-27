// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWFallingPlatform.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "GameFramework/Character.h"
#include "UWObjects.h"

AUWFallingPlatform::AUWFallingPlatform()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	NetworkOptimizationComponent = CreateDefaultSubobject<UUWNetworkOptimizationComponent>(TEXT("NetworkOptimization"));
	NetworkOptimizationComponent->NetworkPreset = EUWNetworkPreset::MediumFrequency;

	PlatformMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlatformMesh"));
	PlatformMesh->SetupAttachment(Root);
	PlatformMesh->SetMobility(EComponentMobility::Movable);
	PlatformMesh->SetCollisionProfileName(TEXT("BlockAll"));

	TriggerVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerVolume"));
	TriggerVolume->SetupAttachment(Root);
	TriggerVolume->SetBoxExtent(FVector(75.0f, 75.0f, 10.0f));
	TriggerVolume->SetRelativeLocation(FVector(0.0f, 0.0f, 15.0f));
	TriggerVolume->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	TriggerVolume->SetGenerateOverlapEvents(true);
}

void AUWFallingPlatform::BeginPlay()
{
	Super::BeginPlay();

	OriginalLocation = GetActorLocation();

	if (PlatformMesh)
	{
		OriginalMeshRelativeLocation = PlatformMesh->GetRelativeLocation();
	}

	if (TriggerVolume)
	{
		TriggerVolume->OnComponentBeginOverlap.AddDynamic(this, &AUWFallingPlatform::OnOverlapBegin);
	}
}

void AUWFallingPlatform::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	switch (PlatformState)
	{
	case EUWFallingPlatformState::Shaking:
		UpdateShaking(DeltaTime);
		break;

	case EUWFallingPlatformState::Falling:
		UpdateFalling(DeltaTime);
		break;

	case EUWFallingPlatformState::Resetting:
		UpdateResetting(DeltaTime);
		break;

	case EUWFallingPlatformState::Stable:
	default:
		break;
	}
}

void AUWFallingPlatform::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWFallingPlatform, PlatformState);
}

void AUWFallingPlatform::OnRep_PlatformState()
{
	// Client-side state change handling
	if (PlatformState == EUWFallingPlatformState::Stable && PlatformMesh)
	{
		PlatformMesh->SetRelativeLocation(OriginalMeshRelativeLocation);
	}
}

void AUWFallingPlatform::OnOverlapBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == this)
	{
		return;
	}

	if (IsDisabled() || !IsActive())
	{
		return;
	}

	// Only trigger from Stable state
	if (PlatformState != EUWFallingPlatformState::Stable)
	{
		return;
	}

	// Only trigger on pawns/characters stepping on
	if (!Cast<APawn>(OtherActor))
	{
		return;
	}

	TriggerFall();
}

void AUWFallingPlatform::TriggerFall()
{
	if (PlatformState != EUWFallingPlatformState::Stable)
	{
		return;
	}

	SetPlatformState(EUWFallingPlatformState::Shaking);
	StateTimer = 0.0f;
	DistanceFallen = 0.0f;
	bWaitingForReset = false;

	OnPlatformTriggered.Broadcast(this);
	K2_OnPlatformTriggered();

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("PlatformTriggered"));
	Payload.bBoolValue = true;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("PlatformTriggered")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("FallingPlatform %s: Triggered, shaking for %.1fs"),
		*GetName(), FallDelay);
}

void AUWFallingPlatform::UpdateShaking(float DeltaTime)
{
	StateTimer += DeltaTime;

	// Apply shake effect to the mesh
	if (PlatformMesh && ShakeAmplitude > 0.0f)
	{
		const float ShakeX = FMath::RandRange(-ShakeAmplitude, ShakeAmplitude);
		const float ShakeY = FMath::RandRange(-ShakeAmplitude, ShakeAmplitude);
		FVector ShakeOffset = OriginalMeshRelativeLocation + FVector(ShakeX, ShakeY, 0.0f);
		PlatformMesh->SetRelativeLocation(ShakeOffset);
	}

	// Transition to falling after delay
	if (StateTimer >= FallDelay)
	{
		// Reset mesh to original position before falling
		if (PlatformMesh)
		{
			PlatformMesh->SetRelativeLocation(OriginalMeshRelativeLocation);
		}

		SetPlatformState(EUWFallingPlatformState::Falling);
		StateTimer = 0.0f;

		OnPlatformFell.Broadcast(this);
		K2_OnPlatformFell();

		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("PlatformFell"));
		Payload.bBoolValue = true;
		Payload.RelatedActor = this;
		SendSignal(FName(TEXT("PlatformFell")), Payload);

		UE_LOG(LogUWObjects, Verbose, TEXT("FallingPlatform %s: Started falling"), *GetName());
	}
}

void AUWFallingPlatform::UpdateFalling(float DeltaTime)
{
	// Skip movement while waiting for the reset timer
	if (bWaitingForReset)
	{
		return;
	}

	const float FallDistance = FallSpeed * DeltaTime;
	DistanceFallen += FallDistance;

	FVector NewLocation = GetActorLocation();
	NewLocation.Z -= FallDistance;
	SetActorLocation(NewLocation);

	// Stop falling when max distance reached
	if (DistanceFallen >= MaxFallDistance)
	{
		if (bResetAfterFall)
		{
			// Disable collision so it doesn't block anything while invisible/off-screen
			if (PlatformMesh)
			{
				PlatformMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
			if (TriggerVolume)
			{
				TriggerVolume->SetGenerateOverlapEvents(false);
			}

			// Mark as waiting so UpdateFalling skips movement until reset
			bWaitingForReset = true;

			// Wait before resetting
			if (GetWorld())
			{
				GetWorld()->GetTimerManager().SetTimer(
					ResetDelayTimerHandle,
					this,
					&AUWFallingPlatform::BeginReset,
					ResetDelay,
					false
				);
			}
		}
		else
		{
			// Platform stays fallen permanently
			SetPlatformState(EUWFallingPlatformState::Stable);
		}
	}
}

void AUWFallingPlatform::UpdateResetting(float DeltaTime)
{
	const FVector CurrentLocation = GetActorLocation();
	const FVector NewLocation = FMath::VInterpTo(CurrentLocation, OriginalLocation, DeltaTime, ResetInterpSpeed);
	SetActorLocation(NewLocation);

	// Check if close enough to snap
	if (FVector::Distance(NewLocation, OriginalLocation) < 1.0f)
	{
		SetActorLocation(OriginalLocation);
		SetPlatformState(EUWFallingPlatformState::Stable);
		DistanceFallen = 0.0f;

		// Re-enable collision
		if (PlatformMesh)
		{
			PlatformMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		}
		if (TriggerVolume)
		{
			TriggerVolume->SetGenerateOverlapEvents(true);
		}

		OnPlatformReset.Broadcast(this);
		K2_OnPlatformReset();

		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("PlatformReset"));
		Payload.bBoolValue = true;
		Payload.RelatedActor = this;
		SendSignal(FName(TEXT("PlatformReset")), Payload);

		UE_LOG(LogUWObjects, Verbose, TEXT("FallingPlatform %s: Reset to original position"), *GetName());
	}
}

void AUWFallingPlatform::BeginReset()
{
	bWaitingForReset = false;
	SetPlatformState(EUWFallingPlatformState::Resetting);
}

void AUWFallingPlatform::SetPlatformState(EUWFallingPlatformState NewState)
{
	if (PlatformState == NewState)
	{
		return;
	}

	PlatformState = NewState;
}

void AUWFallingPlatform::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("TriggerFall")))
	{
		TriggerFall();
	}
	else if (SignalName == FName(TEXT("Reset")))
	{
		Reset();
	}
}

void AUWFallingPlatform::Reset()
{
	Super::Reset();

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(ResetDelayTimerHandle);
	}

	PlatformState = EUWFallingPlatformState::Stable;
	StateTimer = 0.0f;
	DistanceFallen = 0.0f;
	bWaitingForReset = false;

	SetActorLocation(OriginalLocation);

	if (PlatformMesh)
	{
		PlatformMesh->SetRelativeLocation(OriginalMeshRelativeLocation);
		PlatformMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}

	if (TriggerVolume)
	{
		TriggerVolume->SetGenerateOverlapEvents(true);
	}
}
