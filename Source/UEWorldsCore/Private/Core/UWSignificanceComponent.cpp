// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWSignificanceComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

UUWSignificanceComponent::UUWSignificanceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f;
}

void UUWSignificanceComponent::BeginPlay()
{
	Super::BeginPlay();
	ForceEvaluate();
}

void UUWSignificanceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	TimeSinceLastEval += DeltaTime;
	if (TimeSinceLastEval >= EvaluationInterval)
	{
		TimeSinceLastEval = 0.0f;
		ForceEvaluate();
	}
}

void UUWSignificanceComponent::ForceEvaluate()
{
	UWorld* World = GetWorld();
	if (!World) return;

	AActor* Owner = GetOwner();
	if (!Owner) return;

	FVector OwnerLocation = Owner->GetActorLocation();

	// Find nearest player camera
	float MinDistSq = MAX_FLT;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC && PC->PlayerCameraManager)
		{
			FVector CamLocation = PC->PlayerCameraManager->GetCameraLocation();
			float DistSq = FVector::DistSquared(OwnerLocation, CamLocation);
			MinDistSq = FMath::Min(MinDistSq, DistSq);
		}
	}

	DistanceToCamera = (MinDistSq < MAX_FLT) ? FMath::Sqrt(MinDistSq) : LowToHiddenDistance + 1.0f;

	EUWSignificanceLevel NewLevel = CalculateSignificance(DistanceToCamera);
	if (NewLevel != CurrentLevel)
	{
		CurrentLevel = NewLevel;
		OnSignificanceChanged.Broadcast(CurrentLevel);
	}
}

EUWSignificanceLevel UUWSignificanceComponent::CalculateSignificance(float Distance) const
{
	if (Distance <= HighToMediumDistance)
	{
		return EUWSignificanceLevel::Highest;
	}
	if (Distance <= MediumToLowDistance)
	{
		return EUWSignificanceLevel::Medium;
	}
	if (Distance <= LowToHiddenDistance)
	{
		return EUWSignificanceLevel::Low;
	}
	return EUWSignificanceLevel::Hidden;
}
