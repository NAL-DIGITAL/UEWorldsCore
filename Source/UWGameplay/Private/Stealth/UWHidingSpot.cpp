// Copyright NALWorlds Team. All Rights Reserved.

#include "Stealth/UWHidingSpot.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Character.h"
#include "GameplayTagAssetInterface.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "UWGameplay.h"

AUWHidingSpot::AUWHidingSpot()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	SpotMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SpotMesh"));
	SpotMesh->SetupAttachment(Root);
	SpotMesh->SetCollisionProfileName(TEXT("BlockAll"));

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(Root);
	InteractionBox->SetBoxExtent(FVector(100.0f, 100.0f, 150.0f));
	InteractionBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	InteractionBox->SetGenerateOverlapEvents(true);
}

void AUWHidingSpot::BeginPlay()
{
	Super::BeginPlay();
}

void AUWHidingSpot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWHidingSpot, Occupants);
}

bool AUWHidingSpot::IsHiding(AActor* Actor) const
{
	return Actor && Occupants.Contains(Actor);
}

bool AUWHidingSpot::EnterHidingSpot(AActor* Actor)
{
	if (!Actor || !HasAuthority())
	{
		return false;
	}

	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	if (IsFull())
	{
		return false;
	}

	if (IsHiding(Actor))
	{
		return false;
	}

	Occupants.Add(Actor);
	OccupantEnterTimes.Add(Actor, GetWorld()->GetTimeSeconds());

	ApplyHiddenState(Actor);

	OnOccupantEntered.Broadcast(this, Actor);
	K2_OnOccupantEntered(Actor);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("OccupantEntered"));
	Payload.bBoolValue = true;
	Payload.RelatedActor = Actor;
	SendSignal(FName(TEXT("OccupantEntered")), Payload);

	UE_LOG(LogUWGameplay, Verbose, TEXT("HidingSpot %s: %s entered (occupants: %d/%d)"),
		*GetName(), *Actor->GetName(), Occupants.Num(), MaxOccupants);

	return true;
}

bool AUWHidingSpot::ExitHidingSpot(AActor* Actor)
{
	if (!Actor || !HasAuthority())
	{
		return false;
	}

	if (!IsHiding(Actor))
	{
		return false;
	}

	if (!CanExit(Actor))
	{
		return false;
	}

	Occupants.Remove(Actor);
	OccupantEnterTimes.Remove(Actor);

	RemoveHiddenState(Actor);

	OnOccupantExited.Broadcast(this, Actor);
	K2_OnOccupantExited(Actor);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("OccupantExited"));
	Payload.bBoolValue = false;
	Payload.RelatedActor = Actor;
	SendSignal(FName(TEXT("OccupantExited")), Payload);

	UE_LOG(LogUWGameplay, Verbose, TEXT("HidingSpot %s: %s exited (occupants: %d/%d)"),
		*GetName(), *Actor->GetName(), Occupants.Num(), MaxOccupants);

	return true;
}

bool AUWHidingSpot::CanInteract_Implementation(AActor* InInstigator) const
{
	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	// If already hiding, check if can exit
	if (IsHiding(InInstigator))
	{
		return CanExit(InInstigator);
	}

	// Otherwise check if there's room
	return !IsFull();
}

bool AUWHidingSpot::Interact_Implementation(AActor* InInstigator)
{
	if (IsHiding(InInstigator))
	{
		return ExitHidingSpot(InInstigator);
	}

	return EnterHidingSpot(InInstigator);
}

FText AUWHidingSpot::GetInteractionText_Implementation() const
{
	// If the caller is already hiding, show "Exit" prompt
	return InteractionPrompt;
}

void AUWHidingSpot::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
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
	else if (SignalName == FName(TEXT("ForceExit")))
	{
		// Force all occupants out
		for (int32 i = Occupants.Num() - 1; i >= 0; --i)
		{
			if (Occupants.IsValidIndex(i))
			{
				ExitHidingSpot(Occupants[i]);
			}
		}
	}
}

void AUWHidingSpot::Reset()
{
	Super::Reset();

	for (int32 i = Occupants.Num() - 1; i >= 0; --i)
	{
		if (AActor* Occupant = Occupants[i])
		{
			RemoveHiddenState(Occupant);
		}
	}
	Occupants.Empty();
	OccupantEnterTimes.Empty();
}

void AUWHidingSpot::OnRep_Occupants()
{
	// Client-side update - can drive UI or visual changes
}

void AUWHidingSpot::ApplyHiddenState(AActor* Actor)
{
	if (!Actor)
	{
		return;
	}

	// Add the Hidden tag via IGameplayTagAssetInterface
	const FGameplayTag HiddenTag = FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Hidden")), false);

	// Move actor to the hiding spot center
	Actor->SetActorLocation(GetActorLocation());

	// Hide the actor visually from other players
	if (bHidesFromPlayers)
	{
		Actor->SetActorHiddenInGame(true);
		Actor->SetActorEnableCollision(false);
	}

	// For AI hiding, we grant the tag so AI perception filters can check it.
	// The AI perception system should be configured to ignore actors with UW.State.Hidden.
	if (bHidesFromAI)
	{
		// Use the actor's tag interface if available
		if (IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(Actor))
		{
			// We use the primitive's signal system to notify AI subsystems
			FUWSignalPayload HidePayload;
			HidePayload.SignalName = FName(TEXT("ActorHidden"));
			HidePayload.bBoolValue = true;
			HidePayload.RelatedActor = Actor;
			if (HiddenTag.IsValid())
			{
				HidePayload.Tags.AddTag(HiddenTag);
			}
			SendSignal(FName(TEXT("ActorHidden")), HidePayload);
		}
	}

	// Disable character movement while hiding
	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
		{
			MoveComp->DisableMovement();
		}
	}
}

void AUWHidingSpot::RemoveHiddenState(AActor* Actor)
{
	if (!Actor)
	{
		return;
	}

	// Restore visibility
	if (bHidesFromPlayers)
	{
		Actor->SetActorHiddenInGame(false);
		Actor->SetActorEnableCollision(true);
	}

	// Notify AI that the actor is no longer hidden
	if (bHidesFromAI)
	{
		FUWSignalPayload UnhidePayload;
		UnhidePayload.SignalName = FName(TEXT("ActorRevealed"));
		UnhidePayload.bBoolValue = false;
		UnhidePayload.RelatedActor = Actor;
		SendSignal(FName(TEXT("ActorRevealed")), UnhidePayload);
	}

	// Restore movement
	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
		{
			MoveComp->SetMovementMode(MOVE_Walking);
		}
	}
}

bool AUWHidingSpot::CanExit(AActor* Actor) const
{
	if (ExitDelay <= 0.0f)
	{
		return true;
	}

	const float* EnterTime = OccupantEnterTimes.Find(Actor);
	if (!EnterTime)
	{
		return true;
	}

	return (GetWorld()->GetTimeSeconds() - *EnterTime) >= ExitDelay;
}
