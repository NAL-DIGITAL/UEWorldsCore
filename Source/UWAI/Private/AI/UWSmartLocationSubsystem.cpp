// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWSmartLocationSubsystem.h"
#include "AI/UWSmartLocation.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

// =============================================================================
// Lifecycle
// =============================================================================

void UUWSmartLocationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Tick at ~1 Hz for proximity activation checks
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &UUWSmartLocationSubsystem::TickSubsystem),
		1.0f // 1 second interval
	);
}

void UUWSmartLocationSubsystem::Deinitialize()
{
	if (TickHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
		TickHandle.Reset();
	}

	RegisteredLocations.Empty();

	Super::Deinitialize();
}

bool UUWSmartLocationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	// Support game worlds and PIE
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

// =============================================================================
// Registration
// =============================================================================

void UUWSmartLocationSubsystem::RegisterLocation(AUWSmartLocation* Location)
{
	if (!Location)
	{
		return;
	}

	TWeakObjectPtr<AUWSmartLocation> WeakLoc(Location);
	if (!RegisteredLocations.Contains(WeakLoc))
	{
		RegisteredLocations.Add(WeakLoc);
	}
}

void UUWSmartLocationSubsystem::UnregisterLocation(AUWSmartLocation* Location)
{
	if (!Location)
	{
		return;
	}

	TWeakObjectPtr<AUWSmartLocation> WeakLoc(Location);
	RegisteredLocations.Remove(WeakLoc);
}

// =============================================================================
// Queries
// =============================================================================

TArray<AUWSmartLocation*> UUWSmartLocationSubsystem::FindLocationsNearby(
	FVector Position, float Radius,
	const FGameplayTagContainer& FilterTags) const
{
	TArray<AUWSmartLocation*> Result;
	const float RadiusSq = Radius * Radius;

	for (const TWeakObjectPtr<AUWSmartLocation>& WeakLoc : RegisteredLocations)
	{
		AUWSmartLocation* Location = WeakLoc.Get();
		if (!Location)
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(Position, Location->GetActorLocation());
		if (DistSq > RadiusSq)
		{
			continue;
		}

		// If filter tags are specified, the location must have ALL of them
		if (!FilterTags.IsEmpty())
		{
			FGameplayTagContainer LocationTags;
			Location->GetOwnedGameplayTags(LocationTags);
			if (!LocationTags.HasAll(FilterTags))
			{
				continue;
			}
		}

		Result.Add(Location);
	}

	return Result;
}

TArray<AUWSmartLocation*> UUWSmartLocationSubsystem::GetActiveLocations() const
{
	TArray<AUWSmartLocation*> Result;

	for (const TWeakObjectPtr<AUWSmartLocation>& WeakLoc : RegisteredLocations)
	{
		AUWSmartLocation* Location = WeakLoc.Get();
		if (Location && Location->IsScriptActive())
		{
			Result.Add(Location);
		}
	}

	return Result;
}

TArray<AUWSmartLocation*> UUWSmartLocationSubsystem::GetRegisteredLocationsBP() const
{
	TArray<AUWSmartLocation*> Result;
	Result.Reserve(RegisteredLocations.Num());

	for (const TWeakObjectPtr<AUWSmartLocation>& WeakLoc : RegisteredLocations)
	{
		if (AUWSmartLocation* Location = WeakLoc.Get())
		{
			Result.Add(Location);
		}
	}

	return Result;
}

// =============================================================================
// Tick
// =============================================================================

bool UUWSmartLocationSubsystem::TickSubsystem(float DeltaTime)
{
	UpdateProximityActivation();
	return true; // Keep ticking
}

void UUWSmartLocationSubsystem::UpdateProximityActivation()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Get first player pawn
	APawn* PlayerPawn = nullptr;
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		PlayerPawn = PC->GetPawn();
	}

	if (!PlayerPawn)
	{
		return;
	}

	const FVector PlayerLocation = PlayerPawn->GetActorLocation();

	for (const TWeakObjectPtr<AUWSmartLocation>& WeakLoc : RegisteredLocations)
	{
		AUWSmartLocation* Location = WeakLoc.Get();
		if (!Location)
		{
			continue;
		}

		// Only auto-manage Script-type emitters
		if (Location->EmitterType != EUWEmitterType::Script)
		{
			continue;
		}

		const float Dist = FVector::Dist(PlayerLocation, Location->GetActorLocation());
		const float ActivationDist = Location->ActivationRadius;
		const float DeactivationDist = ActivationDist * 1.5f; // Hysteresis

		if (!Location->IsScriptActive() && Dist < ActivationDist)
		{
			Location->ActivateScript();
		}
		else if (Location->IsScriptActive() && Dist > DeactivationDist)
		{
			Location->DeactivateScript();
		}
	}
}
