// Copyright NALWorlds Team. All Rights Reserved.

#include "Social/UWPersonalSpaceComponent.h"
#include "UEWorldsGameplay.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Components/PrimitiveComponent.h"
#include "Components/MeshComponent.h"
#include "Engine/OverlapResult.h"

UUWPersonalSpaceComponent::UUWPersonalSpaceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.15f; // ~7 Hz checks
}

void UUWPersonalSpaceComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!bEnabled)
	{
		SetComponentTickEnabled(false);
	}
}

void UUWPersonalSpaceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Clean up any active responses
	for (const auto& Pair : ActiveViolators)
	{
		if (Pair.IsValid())
		{
			RemoveResponse(Pair.Get());
		}
	}

	NearbyActors.Empty();
	ActiveViolators.Empty();
	Super::EndPlay(EndPlayReason);
}

void UUWPersonalSpaceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bEnabled || !GetOwner())
	{
		return;
	}

	ScanForNearbyActors();

	const float CurrentTime = GetWorld()->GetTimeSeconds();

	// Check for new violations (actors that have been in range past grace period)
	for (auto It = NearbyActors.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid())
		{
			It.RemoveCurrent();
			continue;
		}

		AActor* NearbyActor = It->Key.Get();
		const float EntryTime = It->Value;
		const float TimeInRange = CurrentTime - EntryTime;

		if (TimeInRange >= GracePeriod && !ActiveViolators.Contains(It->Key))
		{
			ActiveViolators.Add(It->Key);
			ApplyResponse(NearbyActor);
			OnPersonalSpaceViolated.Broadcast(NearbyActor);
			K2_OnSpaceViolated(NearbyActor);
		}
	}

	// Check for actors that have left
	TArray<TWeakObjectPtr<AActor>> ToRemove;
	for (const auto& ViolatorPtr : ActiveViolators)
	{
		if (!ViolatorPtr.IsValid() || !NearbyActors.Contains(ViolatorPtr))
		{
			ToRemove.Add(ViolatorPtr);
		}
	}

	for (const auto& ViolatorPtr : ToRemove)
	{
		ActiveViolators.Remove(ViolatorPtr);
		if (ViolatorPtr.IsValid())
		{
			RemoveResponse(ViolatorPtr.Get());
			OnPersonalSpaceRestored.Broadcast(ViolatorPtr.Get());
			K2_OnSpaceRestored(ViolatorPtr.Get());
		}
	}
}

// ========================================================================
// Public API
// ========================================================================

void UUWPersonalSpaceComponent::SetEnabled(bool bNewEnabled)
{
	bEnabled = bNewEnabled;
	SetComponentTickEnabled(bEnabled);

	if (!bEnabled)
	{
		// Clean up when disabling
		for (const auto& ViolatorPtr : ActiveViolators)
		{
			if (ViolatorPtr.IsValid())
			{
				RemoveResponse(ViolatorPtr.Get());
			}
		}
		NearbyActors.Empty();
		ActiveViolators.Empty();
	}
}

void UUWPersonalSpaceComponent::SetRadius(float NewRadius)
{
	PersonalSpaceRadius = FMath::Max(NewRadius, 0.0f);
}

void UUWPersonalSpaceComponent::SetResponse(EUWPersonalSpaceResponse NewResponse)
{
	// Remove old responses before changing type
	for (const auto& ViolatorPtr : ActiveViolators)
	{
		if (ViolatorPtr.IsValid())
		{
			RemoveResponse(ViolatorPtr.Get());
		}
	}

	Response = NewResponse;

	// Re-apply with new response type
	for (const auto& ViolatorPtr : ActiveViolators)
	{
		if (ViolatorPtr.IsValid())
		{
			ApplyResponse(ViolatorPtr.Get());
		}
	}
}

TArray<AActor*> UUWPersonalSpaceComponent::GetViolators() const
{
	TArray<AActor*> Result;
	for (const auto& ViolatorPtr : ActiveViolators)
	{
		if (ViolatorPtr.IsValid())
		{
			Result.Add(ViolatorPtr.Get());
		}
	}
	return Result;
}

bool UUWPersonalSpaceComponent::IsPersonalSpaceViolated() const
{
	return ActiveViolators.Num() > 0;
}

void UUWPersonalSpaceComponent::AddExemptActor(AActor* Actor)
{
	if (Actor)
	{
		ExemptActors.AddUnique(Actor);
	}
}

void UUWPersonalSpaceComponent::RemoveExemptActor(AActor* Actor)
{
	ExemptActors.Remove(Actor);
}

// ========================================================================
// Internal
// ========================================================================

bool UUWPersonalSpaceComponent::IsActorExempt(AActor* Actor) const
{
	if (!Actor)
	{
		return true;
	}

	// Same actor
	if (Actor == GetOwner())
	{
		return true;
	}

	// Manually exempted
	if (ExemptActors.Contains(Actor))
	{
		return true;
	}

	// Players-only check
	if (bPlayersOnly)
	{
		const APawn* Pawn = Cast<APawn>(Actor);
		if (!Pawn || !Pawn->IsPlayerControlled())
		{
			return true;
		}
	}

	// Friend/group exemptions would integrate with UWSocialSubsystem and UWGroupSubsystem
	// Those checks are left for integration; the component exposes bExemptFriends and bExemptGroupMembers

	return false;
}

void UUWPersonalSpaceComponent::ApplyResponse(AActor* Violator)
{
	if (!Violator || Response == EUWPersonalSpaceResponse::None)
	{
		return;
	}

	switch (Response)
	{
	case EUWPersonalSpaceResponse::FadeOut:
	{
		// Make the violator visually transparent to the local player
		TArray<UMeshComponent*> Meshes;
		Violator->GetComponents<UMeshComponent>(Meshes);
		for (UMeshComponent* Mesh : Meshes)
		{
			if (Mesh && Mesh->IsVisible())
			{
				Mesh->SetScalarParameterValueOnMaterials(TEXT("Opacity"), 0.2f);
			}
		}
		break;
	}

	case EUWPersonalSpaceResponse::Push:
	{
		const FVector OwnerLocation = GetOwner()->GetActorLocation();
		const FVector ViolatorLocation = Violator->GetActorLocation();
		FVector PushDirection = (ViolatorLocation - OwnerLocation).GetSafeNormal();

		if (PushDirection.IsNearlyZero())
		{
			PushDirection = FVector::ForwardVector;
		}

		if (ACharacter* Character = Cast<ACharacter>(Violator))
		{
			if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
			{
				Movement->AddImpulse(PushDirection * PushForce, true);
			}
		}
		break;
	}

	case EUWPersonalSpaceResponse::Ghost:
	{
		// Disable collision between owner and violator
		if (UPrimitiveComponent* ViolatorRoot = Cast<UPrimitiveComponent>(Violator->GetRootComponent()))
		{
			ViolatorRoot->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
		}
		break;
	}

	case EUWPersonalSpaceResponse::Notify:
		// Events already fired; nothing additional to do
		break;

	default:
		break;
	}

	UE_LOG(LogUWSocial, Verbose, TEXT("Personal space response applied to %s"), *Violator->GetName());
}

void UUWPersonalSpaceComponent::RemoveResponse(AActor* PreviousViolator)
{
	if (!PreviousViolator || Response == EUWPersonalSpaceResponse::None)
	{
		return;
	}

	switch (Response)
	{
	case EUWPersonalSpaceResponse::FadeOut:
	{
		TArray<UMeshComponent*> Meshes;
		PreviousViolator->GetComponents<UMeshComponent>(Meshes);
		for (UMeshComponent* Mesh : Meshes)
		{
			if (Mesh)
			{
				Mesh->SetScalarParameterValueOnMaterials(TEXT("Opacity"), 1.0f);
			}
		}
		break;
	}

	case EUWPersonalSpaceResponse::Ghost:
	{
		if (UPrimitiveComponent* ViolatorRoot = Cast<UPrimitiveComponent>(PreviousViolator->GetRootComponent()))
		{
			ViolatorRoot->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		}
		break;
	}

	default:
		break;
	}
}

void UUWPersonalSpaceComponent::ScanForNearbyActors()
{
	const FVector OwnerLocation = GetOwner()->GetActorLocation();
	const float RadiusSq = PersonalSpaceRadius * PersonalSpaceRadius;
	const float CurrentTime = GetWorld()->GetTimeSeconds();

	// Collect all actors in range using an overlap sphere
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(GetOwner());

	GetWorld()->OverlapMultiByChannel(
		Overlaps,
		OwnerLocation,
		FQuat::Identity,
		ECC_Pawn,
		FCollisionShape::MakeSphere(PersonalSpaceRadius),
		QueryParams);

	// Build the set of currently nearby actors
	TSet<TWeakObjectPtr<AActor>> CurrentlyNearby;

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* OtherActor = Overlap.GetActor();
		if (!OtherActor || IsActorExempt(OtherActor))
		{
			continue;
		}

		TWeakObjectPtr<AActor> WeakActor(OtherActor);
		CurrentlyNearby.Add(WeakActor);

		// Track entry time for new entrants
		if (!NearbyActors.Contains(WeakActor))
		{
			NearbyActors.Add(WeakActor, CurrentTime);
		}
	}

	// Remove actors that are no longer nearby
	TArray<TWeakObjectPtr<AActor>> ToRemove;
	for (auto It = NearbyActors.CreateConstIterator(); It; ++It)
	{
		if (!CurrentlyNearby.Contains(It->Key))
		{
			ToRemove.Add(It->Key);
		}
	}

	for (const auto& ActorPtr : ToRemove)
	{
		NearbyActors.Remove(ActorPtr);
	}
}
