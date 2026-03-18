// Copyright NALWorlds Team. All Rights Reserved.

#include "Horror/UWThreatRadiusComponent.h"
#include "Horror/UWSanityComponent.h"
#include "Horror/UWTensionManagerComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

UUWThreatRadiusComponent::UUWThreatRadiusComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f; // 10 Hz — distance checks don't need 60 Hz
}

void UUWThreatRadiusComponent::BeginPlay()
{
	Super::BeginPlay();

	bTensionManagerSearched = false;
	CachedTensionManager.Reset();

	UE_LOG(LogUWHorror, Log, TEXT("ThreatRadius: Initialized on %s — Radius=%.0f, Inner=%.0f, Layers=%d"),
		*GetOwner()->GetName(), ThreatRadius, InnerRadius, NumIntensityLayers);
}

void UUWThreatRadiusComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector OwnerLocation = Owner->GetActorLocation();

	// Collect all player pawns
	TArray<TWeakObjectPtr<AActor>> CurrentlyInRange;

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}

		APawn* PlayerPawn = PC->GetPawn();
		if (!PlayerPawn)
		{
			continue;
		}

		const float Distance = FVector::Dist(OwnerLocation, PlayerPawn->GetActorLocation());
		if (Distance <= ThreatRadius)
		{
			CurrentlyInRange.Add(TWeakObjectPtr<AActor>(PlayerPawn));
			ProcessActor(PlayerPawn, DeltaTime);
		}
	}

	// Detect exits — actors that were tracked but are no longer in range
	TArray<TWeakObjectPtr<AActor>> StaleKeys;
	for (const auto& Pair : TrackedActorLayers)
	{
		if (!Pair.Key.IsValid())
		{
			StaleKeys.Add(Pair.Key);
			continue;
		}

		bool bStillInRange = false;
		for (const auto& InRange : CurrentlyInRange)
		{
			if (InRange == Pair.Key)
			{
				bStillInRange = true;
				break;
			}
		}

		if (!bStillInRange)
		{
			AActor* Actor = Pair.Key.Get();
			if (Actor)
			{
				OnActorExitedRadius.Broadcast(Actor);
				UE_LOG(LogUWHorror, Verbose, TEXT("ThreatRadius: %s exited radius of %s"),
					*Actor->GetName(), *Owner->GetName());
			}
			StaleKeys.Add(Pair.Key);
		}
	}

	for (const auto& Key : StaleKeys)
	{
		TrackedActorLayers.Remove(Key);
	}
}

// ========== Public API ==========

float UUWThreatRadiusComponent::GetThreatIntensity(const FVector& InListenerLocation) const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return 0.0f;
	}

	const float Distance = FVector::Dist(Owner->GetActorLocation(), InListenerLocation);

	if (Distance >= ThreatRadius)
	{
		return 0.0f;
	}

	if (Distance <= InnerRadius)
	{
		return 1.0f;
	}

	// Smooth gradient between InnerRadius and ThreatRadius
	const float Range = ThreatRadius - InnerRadius;
	if (Range <= 0.0f)
	{
		return 1.0f;
	}

	return 1.0f - FMath::Clamp((Distance - InnerRadius) / Range, 0.0f, 1.0f);
}

int32 UUWThreatRadiusComponent::GetIntensityLayer(const FVector& InListenerLocation) const
{
	const float Intensity = GetThreatIntensity(InListenerLocation);

	if (Intensity <= 0.0f)
	{
		return 0; // Outside radius
	}

	// Map intensity (0,1] to layer [1, NumIntensityLayers]
	// intensity 0.0-0.25 = layer 1, 0.25-0.5 = layer 2, etc. for 4 layers
	const int32 Layer = FMath::Clamp(
		FMath::CeilToInt32(Intensity * static_cast<float>(NumIntensityLayers)),
		1,
		NumIntensityLayers
	);

	return Layer;
}

TArray<AActor*> UUWThreatRadiusComponent::GetAffectedActors() const
{
	TArray<AActor*> Result;
	Result.Reserve(TrackedActorLayers.Num());

	for (const auto& Pair : TrackedActorLayers)
	{
		if (AActor* Actor = Pair.Key.Get())
		{
			Result.Add(Actor);
		}
	}

	return Result;
}

// ========== Private Implementation ==========

void UUWThreatRadiusComponent::ProcessActor(AActor* InActor, float DeltaTime)
{
	if (!InActor)
	{
		return;
	}

	const FVector ActorLocation = InActor->GetActorLocation();
	const float Intensity = GetThreatIntensity(ActorLocation);
	const int32 NewLayer = GetIntensityLayer(ActorLocation);

	TWeakObjectPtr<AActor> WeakActor(InActor);

	// Check if this is a new entry or a layer change
	int32* ExistingLayer = TrackedActorLayers.Find(WeakActor);
	if (!ExistingLayer)
	{
		// New actor entering radius
		TrackedActorLayers.Add(WeakActor, NewLayer);
		OnActorEnteredRadius.Broadcast(InActor, NewLayer);
		UE_LOG(LogUWHorror, Verbose, TEXT("ThreatRadius: %s entered radius of %s at layer %d (intensity=%.2f)"),
			*InActor->GetName(), *GetOwner()->GetName(), NewLayer, Intensity);
	}
	else if (*ExistingLayer != NewLayer)
	{
		// Layer boundary crossed
		const int32 OldLayer = *ExistingLayer;
		*ExistingLayer = NewLayer;
		OnLayerChanged.Broadcast(InActor, OldLayer, NewLayer);
		UE_LOG(LogUWHorror, Verbose, TEXT("ThreatRadius: %s layer changed %d → %d on %s (intensity=%.2f)"),
			*InActor->GetName(), OldLayer, NewLayer, *GetOwner()->GetName(), Intensity);
	}

	// Apply sanity drain
	if (bAffectsSanity && Intensity > 0.0f)
	{
		UUWSanityComponent* SanityComp = InActor->FindComponentByClass<UUWSanityComponent>();
		if (SanityComp)
		{
			// Drain sanity: base decay rate * multiplier * intensity * delta time
			const float DrainAmount = SanityDrainMultiplier * Intensity * DeltaTime;
			SanityComp->ModifySanity(-DrainAmount);
		}
	}

	// Feed tension manager
	if (bFeedsTensionManager && Intensity > 0.0f)
	{
		UUWTensionManagerComponent* TensionMgr = GetTensionManager();
		if (TensionMgr)
		{
			// Find the player controller for this pawn
			APawn* AsPawn = Cast<APawn>(InActor);
			APlayerController* PC = AsPawn ? Cast<APlayerController>(AsPawn->GetController()) : nullptr;
			if (PC)
			{
				TensionMgr->AddTension(PC, TensionFeedRate * Intensity * DeltaTime);
			}
		}
	}
}

UUWTensionManagerComponent* UUWThreatRadiusComponent::GetTensionManager() const
{
	if (CachedTensionManager.IsValid())
	{
		return CachedTensionManager.Get();
	}

	if (bTensionManagerSearched)
	{
		return nullptr; // Already searched and didn't find one
	}

	bTensionManagerSearched = true;

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	AGameStateBase* GameState = World->GetGameState();
	if (!GameState)
	{
		// Game state may not be available yet — allow re-search next tick
		bTensionManagerSearched = false;
		return nullptr;
	}

	UUWTensionManagerComponent* Found = GameState->FindComponentByClass<UUWTensionManagerComponent>();
	if (Found)
	{
		CachedTensionManager = Found;
		UE_LOG(LogUWHorror, Verbose, TEXT("ThreatRadius: Found TensionManager on GameState"));
	}
	else
	{
		UE_LOG(LogUWHorror, Verbose, TEXT("ThreatRadius: No TensionManager found on GameState — tension feed disabled"));
	}

	return Found;
}
