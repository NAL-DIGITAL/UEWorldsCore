// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWSeatableObject.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWSeatableObject::AUWSeatableObject()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	FurnitureMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FurnitureMesh"));
	FurnitureMesh->SetupAttachment(SceneRoot);
	FurnitureMesh->SetCollisionProfileName(TEXT("BlockAll"));

	InteractionVolume = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionVolume"));
	InteractionVolume->SetupAttachment(SceneRoot);
	InteractionVolume->SetSphereRadius(150.0f);
	InteractionVolume->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	InteractionVolume->SetGenerateOverlapEvents(true);
}

void AUWSeatableObject::BeginPlay()
{
	Super::BeginPlay();

	if (bAutoDetectSeats)
	{
		AutoDetectSeatSockets();
	}

	EnsureDefaultSeat();
}

void AUWSeatableObject::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWSeatableObject, Seats);
}

void AUWSeatableObject::OnRep_Seats()
{
	// Client-side notification that seat occupancy changed
}

bool AUWSeatableObject::TrySit(APawn* Pawn, int32 SeatIndex)
{
	if (!Pawn)
	{
		return false;
	}

	// Check if this pawn is already seated here
	if (FindSeatIndexForPawn(Pawn) != INDEX_NONE)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("SeatableObject %s: Pawn %s is already seated."),
			*GetName(), *Pawn->GetName());
		return false;
	}

	// Auto-select seat if -1
	if (SeatIndex < 0)
	{
		SeatIndex = GetAvailableSeatIndex();
	}

	// Validate seat index
	if (!Seats.IsValidIndex(SeatIndex))
	{
		UE_LOG(LogUWObjects, Warning, TEXT("SeatableObject %s: Invalid seat index %d (have %d seats)."),
			*GetName(), SeatIndex, Seats.Num());
		return false;
	}

	FUWSeatSlot& Slot = Seats[SeatIndex];

	// Check if seat is occupied
	if (Slot.bIsOccupied)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("SeatableObject %s: Seat %d already occupied."),
			*GetName(), SeatIndex);
		return false;
	}

	// Store original transform for restoration on stand-up
	OriginalTransforms.Add(TWeakObjectPtr<APawn>(Pawn), Pawn->GetActorTransform());

	// Mark seat as occupied
	Slot.bIsOccupied = true;
	Slot.Occupant = Pawn;

	// Move pawn to seat position
	const FVector WorldSeatPos = GetActorLocation() + GetActorRotation().RotateVector(Slot.SeatOffset);
	const FRotator WorldSeatRot = GetActorRotation() + Slot.SeatRotation;
	Pawn->SetActorLocation(WorldSeatPos);
	Pawn->SetActorRotation(WorldSeatRot);

	// Disable movement if configured
	if (bLockMovement)
	{
		DisableMovementInput(Pawn);
	}

	// Attach pawn to the furniture so it moves with it
	Pawn->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);

	// Broadcast events
	OnPawnSat.Broadcast(Pawn, SeatIndex);
	K2_OnPawnSat(Pawn, SeatIndex);

	UE_LOG(LogUWObjects, Verbose, TEXT("SeatableObject %s: Pawn %s sat in seat %d."),
		*GetName(), *Pawn->GetName(), SeatIndex);

	return true;
}

bool AUWSeatableObject::StandUp(APawn* Pawn)
{
	if (!Pawn)
	{
		return false;
	}

	const int32 SeatIndex = FindSeatIndexForPawn(Pawn);
	if (SeatIndex == INDEX_NONE)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("SeatableObject %s: Pawn %s is not seated here."),
			*GetName(), *Pawn->GetName());
		return false;
	}

	FUWSeatSlot& Slot = Seats[SeatIndex];

	// Detach from furniture
	Pawn->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

	// Restore movement if it was locked
	if (bLockMovement)
	{
		RestoreMovementInput(Pawn);
	}

	// Restore original transform if available
	if (const FTransform* OrigTransform = OriginalTransforms.Find(TWeakObjectPtr<APawn>(Pawn)))
	{
		Pawn->SetActorLocation(OrigTransform->GetLocation());
		Pawn->SetActorRotation(OrigTransform->GetRotation().Rotator());
	}
	OriginalTransforms.Remove(TWeakObjectPtr<APawn>(Pawn));

	// Clear seat slot
	Slot.bIsOccupied = false;
	Slot.Occupant = nullptr;

	// Broadcast events
	OnPawnStoodUp.Broadcast(Pawn, SeatIndex);
	K2_OnPawnStoodUp(Pawn, SeatIndex);

	UE_LOG(LogUWObjects, Verbose, TEXT("SeatableObject %s: Pawn %s stood up from seat %d."),
		*GetName(), *Pawn->GetName(), SeatIndex);

	return true;
}

int32 AUWSeatableObject::GetAvailableSeatIndex() const
{
	for (int32 i = 0; i < Seats.Num(); ++i)
	{
		if (!Seats[i].bIsOccupied)
		{
			return i;
		}
	}
	return INDEX_NONE;
}

int32 AUWSeatableObject::GetOccupantCount() const
{
	int32 Count = 0;
	for (const FUWSeatSlot& Slot : Seats)
	{
		if (Slot.bIsOccupied)
		{
			++Count;
		}
	}
	return Count;
}

bool AUWSeatableObject::IsAnySeatAvailable() const
{
	return GetAvailableSeatIndex() != INDEX_NONE;
}

void AUWSeatableObject::AutoDetectSeatSockets()
{
	if (!FurnitureMesh || !FurnitureMesh->GetStaticMesh())
	{
		return;
	}

	Seats.Empty();

	// Scan for sockets named Seat_0, Seat_1, Seat_2, etc.
	for (int32 i = 0; i < 32; ++i)
	{
		const FName SocketName = FName(*FString::Printf(TEXT("Seat_%d"), i));
		if (FurnitureMesh->DoesSocketExist(SocketName))
		{
			FUWSeatSlot NewSlot;
			const FTransform SocketTransform = FurnitureMesh->GetSocketTransform(SocketName, ERelativeTransformSpace::RTS_Actor);
			NewSlot.SeatOffset = SocketTransform.GetLocation();
			NewSlot.SeatRotation = SocketTransform.GetRotation().Rotator();
			Seats.Add(NewSlot);
		}
		else
		{
			// Stop scanning once we hit a gap
			break;
		}
	}

	UE_LOG(LogUWObjects, Log, TEXT("SeatableObject %s: Auto-detected %d seat sockets."),
		*GetName(), Seats.Num());
}

void AUWSeatableObject::EnsureDefaultSeat()
{
	if (Seats.Num() == 0)
	{
		FUWSeatSlot DefaultSlot;
		DefaultSlot.SeatOffset = DefaultSeatOffset;
		DefaultSlot.SeatRotation = FRotator::ZeroRotator;
		Seats.Add(DefaultSlot);
	}
}

int32 AUWSeatableObject::FindSeatIndexForPawn(APawn* Pawn) const
{
	if (!Pawn)
	{
		return INDEX_NONE;
	}

	for (int32 i = 0; i < Seats.Num(); ++i)
	{
		if (Seats[i].bIsOccupied && Seats[i].Occupant.Get() == Pawn)
		{
			return i;
		}
	}
	return INDEX_NONE;
}

void AUWSeatableObject::DisableMovementInput(APawn* Pawn)
{
	if (ACharacter* Character = Cast<ACharacter>(Pawn))
	{
		if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
		{
			MoveComp->DisableMovement();
		}
	}
	else if (UPawnMovementComponent* MoveComp = Pawn->GetMovementComponent())
	{
		MoveComp->StopMovementImmediately();
		MoveComp->SetComponentTickEnabled(false);
	}
}

void AUWSeatableObject::RestoreMovementInput(APawn* Pawn)
{
	if (ACharacter* Character = Cast<ACharacter>(Pawn))
	{
		if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
		{
			MoveComp->SetMovementMode(MOVE_Walking);
		}
	}
	else if (UPawnMovementComponent* MoveComp = Pawn->GetMovementComponent())
	{
		MoveComp->SetComponentTickEnabled(true);
	}
}
