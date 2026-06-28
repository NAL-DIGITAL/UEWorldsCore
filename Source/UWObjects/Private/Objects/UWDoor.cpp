// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWDoor.h"
#include "Components/StaticMeshComponent.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWItem.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWDoor::AUWDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	NetworkOptimizationComponent = CreateDefaultSubobject<UUWNetworkOptimizationComponent>(TEXT("NetworkOptimization"));
	NetworkOptimizationComponent->NetworkPreset = EUWNetworkPreset::LowFrequency;

	DoorRoot = CreateDefaultSubobject<USceneComponent>(TEXT("DoorRoot"));
	RootComponent = DoorRoot;

	FrameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FrameMesh"));
	FrameMesh->SetupAttachment(DoorRoot);

	DoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorMesh"));
	DoorMesh->SetupAttachment(DoorRoot);
}

void AUWDoor::BeginPlay()
{
	Super::BeginPlay();

	if (DoorMesh)
	{
		InitialDoorTransform = DoorMesh->GetRelativeTransform();
	}

	// Start with tick disabled — enabled when Open/Close is called
	SetActorTickEnabled(false);
}

void AUWDoor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Update door position
	if (!FMath::IsNearlyEqual(CurrentOpenPercent, TargetOpenPercent, 0.001f))
	{
		const float Speed = 1.0f / FMath::Max(OpenTime, 0.01f);
		CurrentOpenPercent = FMath::FInterpConstantTo(CurrentOpenPercent, TargetOpenPercent, DeltaTime, Speed);
		UpdateDoorPosition();

		// Check if reached target
		if (FMath::IsNearlyEqual(CurrentOpenPercent, TargetOpenPercent, 0.001f))
		{
			CurrentOpenPercent = TargetOpenPercent;
			if (CurrentOpenPercent >= 1.0f)
			{
				SetDoorState(EUWDoorState::Open);
				OpenedTime = GetWorld()->GetTimeSeconds();
				K2_OnDoorOpened();

				// If no auto-close, stop ticking
				if (!bAutoClose)
				{
					SetActorTickEnabled(false);
				}
			}
			else if (CurrentOpenPercent <= 0.0f)
			{
				SetDoorState(EUWDoorState::Closed);
				K2_OnDoorClosed();
				SetActorTickEnabled(false);
			}
		}
	}

	// Auto-close
	if (bAutoClose && DoorState == EUWDoorState::Open)
	{
		if (GetWorld()->GetTimeSeconds() - OpenedTime >= OpenDuration)
		{
			Close();
		}
	}
}

void AUWDoor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWDoor, DoorState);
}

void AUWDoor::OnRep_DoorState()
{
	switch (DoorState)
	{
	case EUWDoorState::Open:
		TargetOpenPercent = 1.0f;
		break;
	case EUWDoorState::Closed:
		TargetOpenPercent = 0.0f;
		break;
	case EUWDoorState::Opening:
		TargetOpenPercent = 1.0f;
		SetActorTickEnabled(true);
		break;
	case EUWDoorState::Closing:
		TargetOpenPercent = 0.0f;
		SetActorTickEnabled(true);
		break;
	}
}

void AUWDoor::ReceiveSignal(AUWPrimitive* Source, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Source, SignalName, Payload);

	if (!HasAuthority())
	{
		return;
	}

	// Use bBoolValue for explicit open/close, or toggle by default
	if (SignalName == FName("Open") || (Payload.bBoolValue && SignalName != FName("Close")))
	{
		Open(Payload.RelatedActor);
	}
	else if (SignalName == FName("Close") || (!Payload.bBoolValue && SignalName == FName("Deactivated")))
	{
		Close();
	}
	else
	{
		// Default: toggle on any other signal
		Toggle(Payload.RelatedActor);
	}
}

bool AUWDoor::Open(AActor* Opener)
{
	if (!IsActive())
	{
		return false;
	}

	if (bLocked)
	{
		K2_OnDoorLocked(Opener);
		return false;
	}

	if (DoorState == EUWDoorState::Open || DoorState == EUWDoorState::Opening)
	{
		return false;
	}

	// Determine swing direction
	if (DoorType == EUWDoorType::Swing && bSwingBothWays && Opener)
	{
		const FVector ToOpener = Opener->GetActorLocation() - GetActorLocation();
		const float Dot = FVector::DotProduct(GetActorForwardVector(), ToOpener);
		SwingDirection = (Dot >= 0.0f) ? 1.0f : -1.0f;
	}

	TargetOpenPercent = 1.0f;
	SetDoorState(EUWDoorState::Opening);
	SetActorTickEnabled(true);

	UE_LOG(LogUWObjects, Verbose, TEXT("Door %s: Opening"), *GetName());
	return true;
}

bool AUWDoor::Close()
{
	if (DoorState == EUWDoorState::Closed || DoorState == EUWDoorState::Closing)
	{
		return false;
	}

	TargetOpenPercent = 0.0f;
	SetDoorState(EUWDoorState::Closing);
	SetActorTickEnabled(true);

	UE_LOG(LogUWObjects, Verbose, TEXT("Door %s: Closing"), *GetName());
	return true;
}

bool AUWDoor::Toggle(AActor* Opener)
{
	if (DoorState == EUWDoorState::Open || DoorState == EUWDoorState::Opening)
	{
		return Close();
	}
	else
	{
		return Open(Opener);
	}
}

bool AUWDoor::TryUnlock(AActor* Opener, FName KeyID)
{
	if (!bLocked)
	{
		return true;
	}

	// No key required
	if (RequiredKeyID.IsNone())
	{
		Unlock();
		return true;
	}

	// Check if opener has the required key
	if (!HasKey(Opener, RequiredKeyID))
	{
		return false;
	}

	// Consume key if configured
	if (bConsumeKey && Opener)
	{
		if (UUWInventoryComponent* Inventory = Opener->FindComponentByClass<UUWInventoryComponent>())
		{
			// Find and remove the key item
			for (int32 i = 0; i < Inventory->GetSlots().Num(); i++)
			{
				FUWInventorySlot Slot = Inventory->GetSlot(i);
				if (Slot.ItemStack.IsValid() && Slot.ItemStack.Item->ItemID == RequiredKeyID)
				{
					Inventory->RemoveItemFromSlot(i, 1);
					break;
				}
			}
		}
	}

	Unlock();
	UE_LOG(LogUWObjects, Verbose, TEXT("Door %s: Unlocked with key %s"), *GetName(), *RequiredKeyID.ToString());
	return true;
}

void AUWDoor::Lock()
{
	bLocked = true;
}

void AUWDoor::Unlock()
{
	bLocked = false;
}

void AUWDoor::UpdateDoorPosition()
{
	if (!DoorMesh)
	{
		return;
	}

	FTransform NewTransform = InitialDoorTransform;

	switch (DoorType)
	{
	case EUWDoorType::Slide:
	case EUWDoorType::Double:
		{
			const FVector Offset = SlideOffset * CurrentOpenPercent;
			NewTransform.SetLocation(InitialDoorTransform.GetLocation() + Offset);
		}
		break;

	case EUWDoorType::Swing:
		{
			const float Angle = SwingAngle * CurrentOpenPercent * SwingDirection;
			const FRotator Rotation(0.0f, Angle, 0.0f);
			NewTransform.SetRotation((InitialDoorTransform.GetRotation().Rotator() + Rotation).Quaternion());
		}
		break;

	case EUWDoorType::Animated:
		// Handled by Blueprint animation
		break;
	}

	DoorMesh->SetRelativeTransform(NewTransform);
}

void AUWDoor::SetDoorState(EUWDoorState NewState)
{
	if (DoorState != NewState)
	{
		DoorState = NewState;
		OnDoorStateChanged.Broadcast(this, NewState);

		// Wake the actor from dormancy so the replicated DoorState reaches clients.
		// AUWDoor uses LowFrequency preset (DORM_DormantPartial) for bandwidth efficiency.
		// When the state actually changes we must flush dormancy so the updated
		// DoorState property is sent to all connections in the next replication frame.
		if (HasAuthority())
		{
			FlushNetDormancy();
		}
	}
}

bool AUWDoor::HasKey(AActor* Opener, FName KeyID) const
{
	if (!Opener || KeyID.IsNone())
	{
		return false;
	}

	// Check if opener has inventory component with the key item
	if (UUWInventoryComponent* Inventory = Opener->FindComponentByClass<UUWInventoryComponent>())
	{
		// Search through inventory for item with matching ItemID
		for (int32 i = 0; i < Inventory->GetSlots().Num(); i++)
		{
			FUWInventorySlot Slot = Inventory->GetSlot(i);
			if (Slot.ItemStack.IsValid() && Slot.ItemStack.Item->ItemID == KeyID)
			{
				return true;
			}
		}
	}

	return false;
}
