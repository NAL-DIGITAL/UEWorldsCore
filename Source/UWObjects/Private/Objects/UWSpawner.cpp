// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWSpawner.h"
#include "Components/BillboardComponent.h"
#include "NavigationSystem.h"
#include "UWObjects.h"

AUWSpawner::AUWSpawner()
{
	PrimaryActorTick.bCanEverTick = true;
	MinTrustRank = 2;

	NetworkOptimizationComponent = CreateDefaultSubobject<UUWNetworkOptimizationComponent>(TEXT("NetworkOptimization"));
	NetworkOptimizationComponent->NetworkPreset = EUWNetworkPreset::LowFrequency;

	SpawnPoint = CreateDefaultSubobject<USceneComponent>(TEXT("SpawnPoint"));
	RootComponent = SpawnPoint;

#if WITH_EDITORONLY_DATA
	SpawnMarker = CreateDefaultSubobject<UBillboardComponent>(TEXT("SpawnMarker"));
	SpawnMarker->SetupAttachment(SpawnPoint);
#endif
}

void AUWSpawner::BeginPlay()
{
	Super::BeginPlay();

	// Auto-start for continuous mode
	if (SpawnMode == EUWSpawnMode::Continuous)
	{
		StartSpawning();
	}
}

void AUWSpawner::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	CleanupSpawnedActors();

	if (!bIsSpawning || !IsActive())
	{
		return;
	}

	// Handle wave mode
	if (SpawnMode == EUWSpawnMode::Wave)
	{
		if (bWaitingForWave)
		{
			WaveTimer -= DeltaTime;
			if (WaveTimer <= 0.0f)
			{
				bWaitingForWave = false;
				StartNextWave();
			}
		}
		else
		{
			// Check if wave is cleared
			if (WaveSpawnCount > 0 && GetAliveCount() == 0)
			{
				OnWaveCleared.Broadcast(this, CurrentWave);

				if (TotalWaves == 0 || CurrentWave < TotalWaves)
				{
					bWaitingForWave = true;
					WaveTimer = WaveDelay;
				}
				else
				{
					bIsSpawning = false;
				}
			}
		}
		return;
	}

	// Handle continuous spawning
	if (SpawnMode == EUWSpawnMode::Continuous)
	{
		SpawnTimer += DeltaTime;
		if (SpawnTimer >= SpawnInterval)
		{
			SpawnTimer = 0.0f;
			SpawnOne();
		}
	}
}

TArray<AActor*> AUWSpawner::GetSpawnedActors() const
{
	TArray<AActor*> Result;
	for (const TWeakObjectPtr<AActor>& Actor : SpawnedActors)
	{
		if (AActor* A = Actor.Get())
		{
			Result.Add(A);
		}
	}
	return Result;
}

int32 AUWSpawner::GetAliveCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AActor>& Actor : SpawnedActors)
	{
		if (Actor.IsValid())
		{
			Count++;
		}
	}
	return Count;
}

AActor* AUWSpawner::SpawnOne()
{
	if (!CanSpawn())
	{
		return nullptr;
	}

	const FUWSpawnEntry* Entry = SelectRandomEntry();
	if (!Entry || !Entry->ActorClass)
	{
		return nullptr;
	}

	return SpawnClass(Entry->ActorClass);
}

AActor* AUWSpawner::SpawnClass(TSubclassOf<AActor> ActorClass)
{
	if (!ActorClass || !CanSpawn())
	{
		return nullptr;
	}

	// Find entry for this class
	const FUWSpawnEntry* Entry = nullptr;
	for (const FUWSpawnEntry& E : SpawnEntries)
	{
		if (E.ActorClass == ActorClass)
		{
			Entry = &E;
			break;
		}
	}

	FTransform SpawnTransform = GetSpawnTransform(Entry);

	// Spawn actor
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = bCheckCollision ?
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding :
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AActor* SpawnedActor = GetWorld()->SpawnActor<AActor>(ActorClass, SpawnTransform, SpawnParams);

	if (SpawnedActor)
	{
		SpawnedActors.Add(SpawnedActor);
		TotalSpawnCount++;
		WaveSpawnCount++;

		// Bind to destroy event for respawn mode
		if (SpawnMode == EUWSpawnMode::Respawn)
		{
			SpawnedActor->OnDestroyed.AddDynamic(this, &AUWSpawner::OnSpawnedActorDestroyed);
		}

		// Configure and fire events
		ConfigureSpawnedActor(SpawnedActor);
		OnActorSpawned.Broadcast(this, SpawnedActor, TotalSpawnCount);
		K2_OnActorSpawned(SpawnedActor);

		UE_LOG(LogUWObjects, Verbose, TEXT("Spawner %s: Spawned %s (total: %d, alive: %d)"),
			*GetName(), *SpawnedActor->GetName(), TotalSpawnCount, GetAliveCount());
	}

	return SpawnedActor;
}

void AUWSpawner::StartSpawning()
{
	bIsSpawning = true;
	SpawnTimer = 0.0f;

	if (SpawnMode == EUWSpawnMode::Wave)
	{
		CurrentWave = 0;
		StartNextWave();
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("Spawner %s: Started spawning"), *GetName());
}

void AUWSpawner::StopSpawning()
{
	bIsSpawning = false;

	UE_LOG(LogUWObjects, Verbose, TEXT("Spawner %s: Stopped spawning"), *GetName());
}

void AUWSpawner::DestroyAllSpawned()
{
	for (const TWeakObjectPtr<AActor>& Actor : SpawnedActors)
	{
		if (AActor* A = Actor.Get())
		{
			A->Destroy();
		}
	}
	SpawnedActors.Empty();
}

void AUWSpawner::StartNextWave()
{
	CurrentWave++;
	WaveSpawnCount = 0;

	int32 SpawnCount = ActorsPerWave;
	if (bScaleWaves)
	{
		SpawnCount += (CurrentWave - 1) * WaveScaleAmount;
	}

	OnWaveStarted.Broadcast(this, CurrentWave);

	for (int32 i = 0; i < SpawnCount && CanSpawn(); i++)
	{
		SpawnOne();
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("Spawner %s: Started wave %d (%d actors)"),
		*GetName(), CurrentWave, WaveSpawnCount);
}

void AUWSpawner::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("SpawnOne")))
	{
		SpawnOne();
	}
	else if (SignalName == FName(TEXT("StartSpawning")) || SignalName == FName(TEXT("Start")))
	{
		StartSpawning();
	}
	else if (SignalName == FName(TEXT("StopSpawning")) || SignalName == FName(TEXT("Stop")))
	{
		StopSpawning();
	}
	else if (SignalName == FName(TEXT("DestroyAll")))
	{
		DestroyAllSpawned();
	}
	else if (SignalName == FName(TEXT("Reset")))
	{
		StopSpawning();
		DestroyAllSpawned();
		TotalSpawnCount = 0;
		CurrentWave = 0;
	}
	else
	{
		// Default: any unrecognized signal triggers a single spawn (e.g. Timer → Spawner)
		SpawnOne();
	}
}

void AUWSpawner::Activate()
{
	Super::Activate();

	if (SpawnMode == EUWSpawnMode::Triggered || SpawnMode == EUWSpawnMode::Once)
	{
		if (SpawnMode == EUWSpawnMode::Once)
		{
			SpawnOne();
		}
		else
		{
			StartSpawning();
		}
	}
}

void AUWSpawner::ConfigureSpawnedActor_Implementation(AActor* SpawnedActor)
{
	// Default implementation - can be overridden in Blueprint
}

const FUWSpawnEntry* AUWSpawner::SelectRandomEntry() const
{
	if (SpawnEntries.Num() == 0)
	{
		return nullptr;
	}

	if (SpawnEntries.Num() == 1)
	{
		return &SpawnEntries[0];
	}

	// Calculate total weight
	float TotalWeight = 0.0f;
	for (const FUWSpawnEntry& Entry : SpawnEntries)
	{
		TotalWeight += Entry.Weight;
	}

	// Select random
	float RandomValue = FMath::FRandRange(0.0f, TotalWeight);
	float CurrentWeight = 0.0f;

	for (const FUWSpawnEntry& Entry : SpawnEntries)
	{
		CurrentWeight += Entry.Weight;
		if (RandomValue <= CurrentWeight)
		{
			return &Entry;
		}
	}

	return &SpawnEntries.Last();
}

FTransform AUWSpawner::GetSpawnTransform(const FUWSpawnEntry* Entry) const
{
	FTransform Result = SpawnPoint->GetComponentTransform();

	if (Entry && Entry->bUseRelativeTransform)
	{
		Result = Entry->RelativeTransform * Result;
	}

	if (bRandomLocation)
	{
		FVector RandomOffset = FMath::VRand() * FMath::FRandRange(0.0f, SpawnRadius);
		RandomOffset.Z = 0.0f;

		FVector NewLocation = Result.GetLocation() + RandomOffset;

		if (bSnapToGround)
		{
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByChannel(Hit,
				NewLocation + FVector(0, 0, 500),
				NewLocation - FVector(0, 0, 1000),
				ECC_WorldStatic))
			{
				NewLocation.Z = Hit.Location.Z;
			}
		}

		Result.SetLocation(NewLocation);
	}

	return Result;
}

bool AUWSpawner::FindValidSpawnLocation(FVector& OutLocation) const
{
	// Use navigation system if available
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (NavSys && bRandomLocation)
	{
		FNavLocation NavLocation;
		if (NavSys->GetRandomReachablePointInRadius(SpawnPoint->GetComponentLocation(), SpawnRadius, NavLocation))
		{
			OutLocation = NavLocation.Location;
			return true;
		}
	}

	OutLocation = SpawnPoint->GetComponentLocation();
	return true;
}

void AUWSpawner::OnSpawnedActorDestroyed(AActor* DestroyedActor)
{
	SpawnedActors.Remove(DestroyedActor);

	if (SpawnMode == EUWSpawnMode::Respawn && bIsSpawning)
	{
		// Schedule respawn
		FTimerHandle TimerHandle;
		GetWorld()->GetTimerManager().SetTimer(TimerHandle,
			FTimerDelegate::CreateWeakLambda(this, [this]() { SpawnOne(); }),
			RespawnDelay, false);
	}
}

void AUWSpawner::CleanupSpawnedActors()
{
	SpawnedActors.RemoveAll([](const TWeakObjectPtr<AActor>& A) { return !A.IsValid(); });
}

bool AUWSpawner::CanSpawn() const
{
	if (!IsActive())
	{
		return false;
	}

	if (MaxAlive > 0 && GetAliveCount() >= MaxAlive)
	{
		return false;
	}

	if (TotalSpawnLimit > 0 && TotalSpawnCount >= TotalSpawnLimit)
	{
		return false;
	}

	if (SpawnEntries.Num() == 0)
	{
		return false;
	}

	return true;
}
