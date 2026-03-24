// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWZipline.h"
#include "Components/SplineComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWZipline::AUWZipline()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	ZiplineSpline = CreateDefaultSubobject<USplineComponent>(TEXT("ZiplineSpline"));
	ZiplineSpline->SetupAttachment(Root);

	StartInteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("StartInteractionBox"));
	StartInteractionBox->SetupAttachment(Root);
	StartInteractionBox->SetBoxExtent(FVector(100.0f, 100.0f, 150.0f));
	StartInteractionBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	StartInteractionBox->SetGenerateOverlapEvents(true);

	EndInteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("EndInteractionBox"));
	EndInteractionBox->SetupAttachment(Root);
	EndInteractionBox->SetBoxExtent(FVector(100.0f, 100.0f, 150.0f));
	EndInteractionBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	EndInteractionBox->SetGenerateOverlapEvents(true);
}

void AUWZipline::BeginPlay()
{
	Super::BeginPlay();

	// Position interaction boxes at spline endpoints
	if (ZiplineSpline)
	{
		const int32 LastIndex = ZiplineSpline->GetNumberOfSplinePoints() - 1;
		if (LastIndex >= 0)
		{
			StartInteractionBox->SetWorldLocation(ZiplineSpline->GetLocationAtSplinePoint(0, ESplineCoordinateSpace::World));
			EndInteractionBox->SetWorldLocation(ZiplineSpline->GetLocationAtSplinePoint(LastIndex, ESplineCoordinateSpace::World));
		}
	}
}

void AUWZipline::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (HasAuthority() && RiderStates.Num() > 0)
	{
		UpdateRiders(DeltaTime);
	}
}

void AUWZipline::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWZipline, Riders);
}

bool AUWZipline::AttachRider(AActor* Rider, bool bFromEnd)
{
	if (!Rider || !HasAuthority())
	{
		return false;
	}

	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	// Check if already riding
	for (const FRiderState& State : RiderStates)
	{
		if (State.Actor == Rider)
		{
			return false;
		}
	}

	if (!ZiplineSpline)
	{
		return false;
	}

	// If from end and not bidirectional, deny
	if (bFromEnd && !bBidirectional)
	{
		return false;
	}

	FRiderState NewState;
	NewState.Actor = Rider;
	NewState.bForward = !bFromEnd;
	NewState.CurrentDistance = bFromEnd ? ZiplineSpline->GetSplineLength() : 0.0f;
	RiderStates.Add(NewState);

	Riders.Add(Rider);

	// Disable character movement while on zipline
	if (ACharacter* Character = Cast<ACharacter>(Rider))
	{
		if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
		{
			MoveComp->DisableMovement();
		}
	}

	PrimaryActorTick.SetTickFunctionEnable(true);

	OnRiderAttached.Broadcast(this, Rider);
	K2_OnRiderAttached(Rider);

	UE_LOG(LogUWObjects, Verbose, TEXT("Zipline %s: Rider %s attached (from %s)"),
		*GetName(), *Rider->GetName(), bFromEnd ? TEXT("end") : TEXT("start"));

	return true;
}

void AUWZipline::DetachRider(AActor* Rider)
{
	if (!Rider)
	{
		return;
	}

	int32 FoundIndex = INDEX_NONE;
	for (int32 i = 0; i < RiderStates.Num(); ++i)
	{
		if (RiderStates[i].Actor == Rider)
		{
			FoundIndex = i;
			break;
		}
	}

	if (FoundIndex == INDEX_NONE)
	{
		return;
	}

	RiderStates.RemoveAt(FoundIndex);
	Riders.Remove(Rider);

	// Re-enable character movement
	if (ACharacter* Character = Cast<ACharacter>(Rider))
	{
		if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
		{
			MoveComp->SetMovementMode(MOVE_Falling);
		}
	}

	if (RiderStates.Num() == 0)
	{
		PrimaryActorTick.SetTickFunctionEnable(false);
	}

	BroadcastZiplineUsed(Rider);

	OnRiderDetached.Broadcast(this, Rider);
	K2_OnRiderDetached(Rider);

	UE_LOG(LogUWObjects, Verbose, TEXT("Zipline %s: Rider %s detached"),
		*GetName(), *Rider->GetName());
}

void AUWZipline::UpdateRiders(float DeltaTime)
{
	if (!ZiplineSpline)
	{
		return;
	}

	const float SplineLength = ZiplineSpline->GetSplineLength();

	for (int32 i = RiderStates.Num() - 1; i >= 0; --i)
	{
		FRiderState& State = RiderStates[i];
		AActor* Rider = State.Actor.Get();

		if (!IsValid(Rider))
		{
			RiderStates.RemoveAt(i);
			continue;
		}

		// Advance along spline
		const float Direction = State.bForward ? 1.0f : -1.0f;
		State.CurrentDistance += Speed * Direction * DeltaTime;

		// Check bounds
		bool bReachedEnd = false;
		if (State.bForward && State.CurrentDistance >= SplineLength)
		{
			State.CurrentDistance = SplineLength;
			bReachedEnd = true;
		}
		else if (!State.bForward && State.CurrentDistance <= 0.0f)
		{
			State.CurrentDistance = 0.0f;
			bReachedEnd = true;
		}

		// Move the rider
		const FVector NewLocation = ZiplineSpline->GetLocationAtDistanceAlongSpline(State.CurrentDistance, ESplineCoordinateSpace::World);
		Rider->SetActorLocation(NewLocation);

		// Orient rider along the spline tangent
		const FRotator SplineRot = ZiplineSpline->GetRotationAtDistanceAlongSpline(State.CurrentDistance, ESplineCoordinateSpace::World);
		Rider->SetActorRotation(FRotator(0.0f, SplineRot.Yaw, 0.0f));

		if (bReachedEnd && bAutoDetach)
		{
			DetachRider(Rider);
		}
	}
}

bool AUWZipline::IsCloserToStart(AActor* Rider) const
{
	if (!Rider || !ZiplineSpline)
	{
		return true;
	}

	const FVector RiderLoc = Rider->GetActorLocation();
	const FVector StartLoc = ZiplineSpline->GetLocationAtSplinePoint(0, ESplineCoordinateSpace::World);
	const int32 LastIndex = ZiplineSpline->GetNumberOfSplinePoints() - 1;
	const FVector EndLoc = ZiplineSpline->GetLocationAtSplinePoint(FMath::Max(0, LastIndex), ESplineCoordinateSpace::World);

	return FVector::DistSquared(RiderLoc, StartLoc) < FVector::DistSquared(RiderLoc, EndLoc);
}

void AUWZipline::BroadcastZiplineUsed(AActor* Rider)
{
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("ZiplineUsed"));
	Payload.bBoolValue = true;
	Payload.RelatedActor = Rider;
	SendSignal(FName(TEXT("ZiplineUsed")), Payload);
}

bool AUWZipline::CanInteract_Implementation(AActor* InInstigator) const
{
	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	// Check if already riding
	for (const FRiderState& State : RiderStates)
	{
		if (State.Actor == InInstigator)
		{
			return false;
		}
	}

	return true;
}

bool AUWZipline::Interact_Implementation(AActor* InInstigator)
{
	const bool bFromEnd = !IsCloserToStart(InInstigator);
	return AttachRider(InInstigator, bFromEnd);
}

FText AUWZipline::GetInteractionText_Implementation() const
{
	return InteractionPrompt;
}

void AUWZipline::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Activate")))
	{
		Activate();
	}
	else if (SignalName == FName(TEXT("Deactivate")))
	{
		Deactivate();
	}
}

void AUWZipline::Reset()
{
	Super::Reset();

	// Detach all riders
	for (int32 i = RiderStates.Num() - 1; i >= 0; --i)
	{
		if (AActor* Rider = RiderStates[i].Actor.Get())
		{
			DetachRider(Rider);
		}
	}
	RiderStates.Empty();
	Riders.Empty();
}
