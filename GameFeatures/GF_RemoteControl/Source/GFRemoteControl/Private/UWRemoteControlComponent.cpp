// Copyright NALWorlds Team. All Rights Reserved.

#include "UWRemoteControlComponent.h"
#include "AIController.h"
#include "Blueprint/AIBlueprintHelperLibrary.h"
#include "Navigation/PathFollowingComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"

UUWRemoteControlComponent::UUWRemoteControlComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

FString UUWRemoteControlComponent::MoveTo(const FVector& Location)
{
	// Generate unique request ID
	CurrentRequestId = FString::Printf(TEXT("req_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Short));
	MoveStatus = EUWMoveRequestStatus::InProgress;

	APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!OwnerPawn)
	{
		UE_LOG(LogTemp, Error, TEXT("UWRemoteControl: MoveTo failed - owner is not a pawn"));
		MoveStatus = EUWMoveRequestStatus::Failed;
		return CurrentRequestId;
	}

	AController* Controller = OwnerPawn->GetController();
	if (!Controller)
	{
		UE_LOG(LogTemp, Error, TEXT("UWRemoteControl: MoveTo failed - pawn has no controller"));
		MoveStatus = EUWMoveRequestStatus::Failed;
		return CurrentRequestId;
	}

	// Bind completion callback via PathFollowingComponent (remove previous binding first)
	UPathFollowingComponent* PathComp = Controller->FindComponentByClass<UPathFollowingComponent>();
	if (PathComp)
	{
		PathComp->OnRequestFinished.RemoveAll(this);
		PathComp->OnRequestFinished.AddUObject(this, &UUWRemoteControlComponent::OnMoveCompleted);
	}

	// SimpleMoveToLocation works with any controller — it internally
	// gets or creates a PathFollowingComponent and uses the NavSystem
	UAIBlueprintHelperLibrary::SimpleMoveToLocation(Controller, Location);

	// If PathComp was null before, try to bind after SimpleMoveToLocation
	// (it may have created one)
	if (!PathComp)
	{
		PathComp = Controller->FindComponentByClass<UPathFollowingComponent>();
		if (PathComp)
		{
			PathComp->OnRequestFinished.RemoveAll(this);
			PathComp->OnRequestFinished.AddUObject(this, &UUWRemoteControlComponent::OnMoveCompleted);
		}
	}

	UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: MoveTo [%s] -> (%.1f, %.1f, %.1f)"),
		*CurrentRequestId, Location.X, Location.Y, Location.Z);

	return CurrentRequestId;
}

void UUWRemoteControlComponent::OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	if (Result.IsSuccess())
	{
		MoveStatus = EUWMoveRequestStatus::Completed;
		UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: Move [%s] completed"), *CurrentRequestId);
	}
	else if (Result.IsInterrupted())
	{
		MoveStatus = EUWMoveRequestStatus::Failed;
		UE_LOG(LogTemp, Warning, TEXT("UWRemoteControl: Move [%s] interrupted"), *CurrentRequestId);
	}
	else
	{
		MoveStatus = EUWMoveRequestStatus::Failed;
		UE_LOG(LogTemp, Warning, TEXT("UWRemoteControl: Move [%s] failed (code=%d)"),
			*CurrentRequestId, static_cast<int32>(Result.Code));
	}
}

void UUWRemoteControlComponent::LookAt(const FVector& Target)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	FVector Direction = Target - Owner->GetActorLocation();
	if (!Direction.IsNearlyZero())
	{
		FRotator NewRotation = Direction.Rotation();
		Owner->SetActorRotation(NewRotation);

		// Also set controller rotation if pawn
		APawn* OwnerPawn = Cast<APawn>(Owner);
		if (OwnerPawn && OwnerPawn->GetController())
		{
			OwnerPawn->GetController()->SetControlRotation(NewRotation);
		}
	}
}

FVector UUWRemoteControlComponent::GetCurrentLocation() const
{
	AActor* Owner = GetOwner();
	return Owner ? Owner->GetActorLocation() : FVector::ZeroVector;
}

FRotator UUWRemoteControlComponent::GetCurrentRotation() const
{
	AActor* Owner = GetOwner();
	return Owner ? Owner->GetActorRotation() : FRotator::ZeroRotator;
}

bool UUWRemoteControlComponent::RequirePlayerMode(const TCHAR* ActionName) const
{
	if (Mode != EUWRemoteControlMode::Player)
	{
		UE_LOG(LogTemp, Error, TEXT("UWRemoteControl: %s requires Player mode (current: Spectator)"), ActionName);
		return false;
	}
	return true;
}

void UUWRemoteControlComponent::Interact(const FString& ActorId)
{
	if (!RequirePlayerMode(TEXT("Interact"))) return;

	if (ActorId.IsEmpty())
	{
		UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: Interact with nearest actor"));
	}
	else
	{
		UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: Interact with actor '%s'"), *ActorId);
	}

	// TODO: Hook into actual interaction system (UWInteractable interface) when ready
}

void UUWRemoteControlComponent::UseAbility(FGameplayTag AbilityTag)
{
	if (!RequirePlayerMode(TEXT("UseAbility"))) return;

	UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: UseAbility '%s'"), *AbilityTag.ToString());

	// TODO: Hook into GAS — GetOwner()->FindComponentByClass<UAbilitySystemComponent>()
	// then TryActivateAbilityByTag
}

void UUWRemoteControlComponent::UseItem(const FString& ItemId)
{
	if (!RequirePlayerMode(TEXT("UseItem"))) return;

	UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: UseItem '%s'"), *ItemId);

	// TODO: Hook into inventory system when ready
}

void UUWRemoteControlComponent::Attack(const FString& TargetId)
{
	if (!RequirePlayerMode(TEXT("Attack"))) return;

	if (TargetId.IsEmpty())
	{
		UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: Attack nearest target"));
	}
	else
	{
		UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: Attack target '%s'"), *TargetId);
	}

	// TODO: Hook into combat system — trigger primary attack ability
}
