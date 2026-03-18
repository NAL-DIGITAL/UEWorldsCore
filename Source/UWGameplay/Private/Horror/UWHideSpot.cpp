// Copyright NALWorlds Team. All Rights Reserved.

#include "Horror/UWHideSpot.h"
#include "Horror/UWSanityComponent.h"
#include "UWGameplay.h"
#include "Net/UnrealNetwork.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Pawn.h"
#include "GameplayTagAssetInterface.h"
#include "TimerManager.h"

AUWHideSpot::AUWHideSpot()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	HideMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HideMesh"));
	HideMesh->SetupAttachment(SceneRoot);
	HideMesh->SetCollisionProfileName(TEXT("BlockAll"));

	InteractionVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionVolume"));
	InteractionVolume->SetupAttachment(SceneRoot);
	InteractionVolume->SetBoxExtent(FVector(100.0f, 100.0f, 100.0f));
	InteractionVolume->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	InteractionVolume->SetGenerateOverlapEvents(true);

	HiddenPosition = CreateDefaultSubobject<USceneComponent>(TEXT("HiddenPosition"));
	HiddenPosition->SetupAttachment(SceneRoot);
	HiddenPosition->SetRelativeLocation(FVector(0.0f, 0.0f, 0.0f));
}

void AUWHideSpot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWHideSpot, bIsOccupied);
}

bool AUWHideSpot::TryHide(APawn* Pawn)
{
	if (!Pawn)
	{
		return false;
	}

	if (!CanHide(Pawn))
	{
		return false;
	}

	if (GetLocalRole() != ROLE_Authority)
	{
		return false;
	}

	// Store original location for exit
	StoredLocations.Add(TWeakObjectPtr<APawn>(Pawn), Pawn->GetActorLocation());

	// Add to occupants
	Occupants.Add(TWeakObjectPtr<APawn>(Pawn));
	OccupantCount = Occupants.Num();
	UpdateOccupiedState();

	if (EntryTime > 0.0f)
	{
		// Delayed entry: set a timer then apply effects
		FTimerHandle& TimerHandle = EntryTimers.FindOrAdd(TWeakObjectPtr<APawn>(Pawn));
		FTimerDelegate TimerDelegate;
		TimerDelegate.BindLambda([this, WeakPawn = TWeakObjectPtr<APawn>(Pawn)]()
		{
			if (APawn* PawnPtr = WeakPawn.Get())
			{
				ApplyHideEffects(PawnPtr);
				OnPawnHidden.Broadcast(PawnPtr);
				UE_LOG(LogUWGameplay, Log, TEXT("UWHideSpot: %s is now hidden in %s"),
					*PawnPtr->GetName(), *GetName());
			}
			EntryTimers.Remove(WeakPawn);
		});
		GetWorldTimerManager().SetTimer(TimerHandle, TimerDelegate, EntryTime, false);
	}
	else
	{
		// Immediate entry
		ApplyHideEffects(Pawn);
		OnPawnHidden.Broadcast(Pawn);
		UE_LOG(LogUWGameplay, Log, TEXT("UWHideSpot: %s is now hidden in %s"),
			*Pawn->GetName(), *GetName());
	}

	return true;
}

bool AUWHideSpot::ExitHideSpot(APawn* Pawn)
{
	if (!Pawn)
	{
		return false;
	}

	if (GetLocalRole() != ROLE_Authority)
	{
		return false;
	}

	TWeakObjectPtr<APawn> WeakPawn(Pawn);

	// Check if pawn is actually hidden here
	int32 FoundIndex = Occupants.IndexOfByPredicate([&WeakPawn](const TWeakObjectPtr<APawn>& Other)
	{
		return Other == WeakPawn;
	});

	if (FoundIndex == INDEX_NONE)
	{
		return false;
	}

	// Cancel any pending entry timer
	if (FTimerHandle* EntryTimer = EntryTimers.Find(WeakPawn))
	{
		GetWorldTimerManager().ClearTimer(*EntryTimer);
		EntryTimers.Remove(WeakPawn);
	}

	// Remove hide effects
	RemoveHideEffects(Pawn);

	// Restore original location if stored
	if (FVector* OriginalLoc = StoredLocations.Find(WeakPawn))
	{
		Pawn->SetActorLocation(*OriginalLoc);
		StoredLocations.Remove(WeakPawn);
	}

	// Remove from occupants
	Occupants.RemoveAt(FoundIndex);
	OccupantCount = Occupants.Num();
	UpdateOccupiedState();

	OnPawnRevealed.Broadcast(Pawn);
	UE_LOG(LogUWGameplay, Log, TEXT("UWHideSpot: %s exited %s"),
		*Pawn->GetName(), *GetName());

	return true;
}

bool AUWHideSpot::IsOccupied() const
{
	return OccupantCount >= MaxOccupants;
}

int32 AUWHideSpot::GetOccupantCount() const
{
	return OccupantCount;
}

bool AUWHideSpot::CanHide(APawn* Pawn) const
{
	if (!Pawn)
	{
		return false;
	}

	// Check capacity
	if (OccupantCount >= MaxOccupants)
	{
		return false;
	}

	// Check if already hiding here
	TWeakObjectPtr<APawn> WeakPawn(Pawn);
	for (const TWeakObjectPtr<APawn>& Occupant : Occupants)
	{
		if (Occupant == WeakPawn)
		{
			return false;
		}
	}

	return true;
}

void AUWHideSpot::ApplyHideEffects(APawn* Pawn)
{
	if (!Pawn)
	{
		return;
	}

	// Store and disable collision
	if (UPrimitiveComponent* RootPrim = Cast<UPrimitiveComponent>(Pawn->GetRootComponent()))
	{
		StoredCollisionState.Add(TWeakObjectPtr<APawn>(Pawn), RootPrim->GetCollisionEnabled());
		RootPrim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	// Move pawn to hidden position
	Pawn->SetActorLocation(HiddenPosition->GetComponentLocation());

	// Hide the pawn visually
	Pawn->SetActorHiddenInGame(true);

	// If bBlocksAIPerception, add the HideTag to the pawn so AI ignores it
	if (bBlocksAIPerception && HideTag.IsValid())
	{
		if (IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(Pawn))
		{
			// The pawn implements the tag interface; AI queries check for this tag
			// We track it ourselves for removal on exit
		}
		// Use the actor's tag list as a fallback approach for AI perception filtering
		Pawn->Tags.AddUnique(*HideTag.ToString());
	}

	// If this spot restores sanity, apply the bonus
	if (bRestoresSanity)
	{
		if (UUWSanityComponent* SanityComp = Pawn->FindComponentByClass<UUWSanityComponent>())
		{
			SanityComp->SetInSafeZone(true);
		}
	}
}

void AUWHideSpot::RemoveHideEffects(APawn* Pawn)
{
	if (!Pawn)
	{
		return;
	}

	TWeakObjectPtr<APawn> WeakPawn(Pawn);

	// Restore collision
	if (ECollisionEnabled::Type* StoredType = StoredCollisionState.Find(WeakPawn))
	{
		if (UPrimitiveComponent* RootPrim = Cast<UPrimitiveComponent>(Pawn->GetRootComponent()))
		{
			RootPrim->SetCollisionEnabled(*StoredType);
		}
		StoredCollisionState.Remove(WeakPawn);
	}

	// Show the pawn
	Pawn->SetActorHiddenInGame(false);

	// Remove AI perception blocking tag
	if (bBlocksAIPerception && HideTag.IsValid())
	{
		Pawn->Tags.Remove(*HideTag.ToString());
	}

	// Remove sanity safe zone bonus
	if (bRestoresSanity)
	{
		if (UUWSanityComponent* SanityComp = Pawn->FindComponentByClass<UUWSanityComponent>())
		{
			SanityComp->SetInSafeZone(false);
		}
	}
}

void AUWHideSpot::UpdateOccupiedState()
{
	// Clean up stale weak pointers
	Occupants.RemoveAll([](const TWeakObjectPtr<APawn>& Ptr)
	{
		return !Ptr.IsValid();
	});
	OccupantCount = Occupants.Num();

	bIsOccupied = (OccupantCount >= MaxOccupants);
}

void AUWHideSpot::OnRep_bIsOccupied()
{
	// Client-side reaction to occupancy changes (e.g., visual feedback)
}
