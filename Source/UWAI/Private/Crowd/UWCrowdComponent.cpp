// Copyright NALWorlds Team. All Rights Reserved.

#include "Crowd/UWCrowdComponent.h"

#include "Crowd/UWCrowdSubsystem.h"
#include "Crowd/UWFormationComponent.h"
#include "Crowd/UWCrowdTags.h"

#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "AIController.h"
#include "Blueprint/AIBlueprintHelperLibrary.h"
#include "Net/UnrealNetwork.h"
#include "NavigationSystem.h"
#include "Engine/World.h"

UUWCrowdComponent::UUWCrowdComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f; // 10 Hz — arrival checks only
	SetIsReplicatedByDefault(true);
}

void UUWCrowdComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UUWCrowdSubsystem* Sys = GetCrowdSubsystem())
	{
		Sys->RegisterCrowdComponent(this);
	}

	ApplyMaxSpeedToOwner();
}

void UUWCrowdComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UUWCrowdSubsystem* Sys = GetCrowdSubsystem())
	{
		Sys->UnregisterCrowdComponent(this);
	}

	if (UUWFormationComponent* Formation = FormationOwner.Get())
	{
		Formation->RemoveMember(GetOwner());
	}

	Super::EndPlay(EndPlayReason);
}

void UUWCrowdComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                       FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Authority-only arrival detection. Clients mirror via replication of CurrentGoal.
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}

	if (!bHasGoal || !bIsCrowdManaged)
	{
		return;
	}

	const float Dist = FVector::Dist(Owner->GetActorLocation(), CurrentGoal);
	if (Dist <= ArrivalRadius)
	{
		const FVector ReachedGoal = CurrentGoal;
		bHasGoal = false;
		CurrentGoal = FVector::ZeroVector;
		OnGoalReached.Broadcast(ReachedGoal);
	}
}

void UUWCrowdComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UUWCrowdComponent, bSelected);
	DOREPLIFETIME(UUWCrowdComponent, CurrentGoal);
	DOREPLIFETIME(UUWCrowdComponent, bHasGoal);
	DOREPLIFETIME(UUWCrowdComponent, StanceTag);
}

// ===== Crowd movement =====

void UUWCrowdComponent::SetCrowdGoal(FVector Dest)
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}

	if (!bIsCrowdManaged)
	{
		return;
	}

	CurrentGoal = Dest;
	bHasGoal = true;
	TryDispatchMovement(Dest);
}

void UUWCrowdComponent::ClearCrowdGoal()
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}

	bHasGoal = false;
	CurrentGoal = FVector::ZeroVector;

	// Stop any active path follow.
	if (const APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		if (AAIController* AI = Cast<AAIController>(Pawn->GetController()))
		{
			AI->StopMovement();
		}
	}
}

bool UUWCrowdComponent::TryDispatchMovement(const FVector& Dest)
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return false;
	}

	AAIController* AI = Cast<AAIController>(Pawn->GetController());
	if (AI)
	{
		// Engine path: AI controller dispatches DetourCrowd via its
		// CrowdFollowingComponent (if present in its constructor overrides).
		// MoveToLocation works whether or not crowd-following is enabled.
		FAIMoveRequest Req(Dest);
		Req.SetAcceptanceRadius(ArrivalRadius);
		Req.SetUsePathfinding(true);
		Req.SetReachTestIncludesAgentRadius(true);
		AI->MoveTo(Req);
		return true;
	}

	// Fallback: simple navigation system path. Works on pawns without an AI controller.
	if (UNavigationSystemV1::GetCurrent(GetWorld()) != nullptr)
	{
		// UE5+ moved SimpleMoveToLocation onto UAIBlueprintHelperLibrary.
		UAIBlueprintHelperLibrary::SimpleMoveToLocation(Pawn->GetController(), Dest);
		return true;
	}

	// Last resort: subsystem-driven Boids will steer the unit in TickComponent above.
	return false;
}

// ===== Formation slot =====

void UUWCrowdComponent::SetFormationSlot(int32 SlotIndex, UUWFormationComponent* Owner)
{
	FormationSlotIndex = SlotIndex;
	FormationOwner = Owner;
}

void UUWCrowdComponent::ClearFormationSlot()
{
	FormationSlotIndex = INDEX_NONE;
	FormationOwner = nullptr;
}

// ===== Selection =====

void UUWCrowdComponent::SetSelected(bool bNewSelected)
{
	if (bSelected == bNewSelected)
	{
		return;
	}
	bSelected = bNewSelected;
	OnRep_Selected();
}

void UUWCrowdComponent::OnRep_Selected()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	if (bSelected)
	{
		OnSelected.Broadcast(Owner);
	}
	else
	{
		OnDeselected.Broadcast(Owner);
	}
}

// ===== Stance =====

void UUWCrowdComponent::SetStanceTag(FGameplayTag InStanceTag)
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}
	StanceTag = InStanceTag;
}

// ===== Internals =====

void UUWCrowdComponent::ApplyMaxSpeedToOwner()
{
	if (const ACharacter* Char = Cast<ACharacter>(GetOwner()))
	{
		if (UCharacterMovementComponent* Move = Char->GetCharacterMovement())
		{
			Move->MaxWalkSpeed = MaxSpeed;
		}
	}
}

UUWCrowdSubsystem* UUWCrowdComponent::GetCrowdSubsystem() const
{
	if (UWorld* World = GetWorld())
	{
		return World->GetSubsystem<UUWCrowdSubsystem>();
	}
	return nullptr;
}
