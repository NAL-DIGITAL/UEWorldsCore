// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWSurvivalSpawnPoint.h"
#include "Components/SceneComponent.h"
#include "Components/BillboardComponent.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "Engine/World.h"

AUWSurvivalSpawnPoint::AUWSurvivalSpawnPoint()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

#if WITH_EDITORONLY_DATA
	EditorBillboard = CreateDefaultSubobject<UBillboardComponent>(TEXT("EditorBillboard"));
	if (EditorBillboard)
	{
		EditorBillboard->SetupAttachment(RootComponent);
		EditorBillboard->SetHiddenInGame(true);
	}
#endif
}

bool AUWSurvivalSpawnPoint::IsAvailableForSpawn() const
{
	if (!bEnabled)
	{
		return false;
	}

	// Check concurrent spawn limit
	if (MaxConcurrentSpawns > 0 && CurrentSpawnCount >= MaxConcurrentSpawns)
	{
		return false;
	}

	// Check if player is in activation range
	if (ActivationRadius > 0.0f && !IsPlayerInRange())
	{
		return false;
	}

	return true;
}

bool AUWSurvivalSpawnPoint::MatchesEnemyType(const FGameplayTag& EnemyTypeTag) const
{
	// If no type tags are set, this point accepts any enemy type
	if (SpawnTypeTags.IsEmpty())
	{
		return true;
	}

	// If no enemy type tag is provided, match any point
	if (!EnemyTypeTag.IsValid())
	{
		return true;
	}

	return SpawnTypeTags.HasTag(EnemyTypeTag);
}

bool AUWSurvivalSpawnPoint::IsPlayerInRange() const
{
	if (ActivationRadius <= 0.0f)
	{
		return true; // Always active
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const FVector SpawnLocation = GetActorLocation();
	const float RadiusSq = ActivationRadius * ActivationRadius;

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

		float DistSq = FVector::DistSquared(SpawnLocation, PlayerPawn->GetActorLocation());
		if (DistSq <= RadiusSq)
		{
			return true;
		}
	}

	return false;
}

FTransform AUWSurvivalSpawnPoint::GetSpawnTransform() const
{
	return GetActorTransform();
}

void AUWSurvivalSpawnPoint::NotifyEnemySpawned()
{
	CurrentSpawnCount++;
}

void AUWSurvivalSpawnPoint::NotifyEnemyKilled()
{
	CurrentSpawnCount = FMath::Max(0, CurrentSpawnCount - 1);
}

void AUWSurvivalSpawnPoint::ResetSpawnTracking()
{
	CurrentSpawnCount = 0;
}
