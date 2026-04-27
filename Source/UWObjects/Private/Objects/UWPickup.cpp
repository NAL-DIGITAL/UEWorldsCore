// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWPickup.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Core/UWSubsystem.h"
#include "UWObjects.h"

AUWPickup::AUWPickup()
{
	PrimaryActorTick.bCanEverTick = true;

	NetworkOptimizationComponent = CreateDefaultSubobject<UUWNetworkOptimizationComponent>(TEXT("NetworkOptimization"));
	NetworkOptimizationComponent->NetworkPreset = EUWNetworkPreset::MediumFrequency;

	PickupRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PickupRoot"));
	RootComponent = PickupRoot;

	PickupMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PickupMesh"));
	PickupMesh->SetupAttachment(PickupRoot);
	PickupMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	PickupCollision = CreateDefaultSubobject<USphereComponent>(TEXT("PickupCollision"));
	PickupCollision->SetupAttachment(PickupRoot);
	PickupCollision->SetSphereRadius(50.0f);
	PickupCollision->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	PickupCollision->OnComponentBeginOverlap.AddDynamic(this, &AUWPickup::OnPickupOverlapBegin);
}

void AUWPickup::BeginPlay()
{
	Super::BeginPlay();

	InitialZ = GetActorLocation().Z;
}

void AUWPickup::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bIsAvailable)
	{
		// Check respawn
		if (bRespawns && (MaxRespawns == 0 || CurrentRespawnCount < MaxRespawns))
		{
			if (GetWorld()->GetTimeSeconds() - CollectedTime >= RespawnTime)
			{
				ForceRespawn();
			}
		}
		return;
	}

	// Visual effects - rotation and bobbing
	if (PickupMesh)
	{
		// Rotation
		if (RotationSpeed != 0.0f)
		{
			FRotator NewRotation = PickupMesh->GetRelativeRotation();
			NewRotation.Yaw += RotationSpeed * DeltaTime;
			PickupMesh->SetRelativeRotation(NewRotation);
		}

		// Bobbing
		if (BobAmplitude != 0.0f)
		{
			const float Time = GetWorld()->GetTimeSeconds();
			const float BobOffset = FMath::Sin(Time * BobFrequency * 2.0f * PI) * BobAmplitude;
			FVector NewLocation = GetActorLocation();
			NewLocation.Z = InitialZ + BobOffset;
			SetActorLocation(NewLocation);
		}
	}
}

float AUWPickup::GetRespawnTimeRemaining() const
{
	if (bIsAvailable)
	{
		return 0.0f;
	}

	const float Elapsed = GetWorld()->GetTimeSeconds() - CollectedTime;
	return FMath::Max(0.0f, RespawnTime - Elapsed);
}

bool AUWPickup::Collect(AActor* Collector)
{
	// Purge stale entries from destroyed actors
	for (auto It = CollectedBy.CreateIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			It.RemoveCurrent();
		}
	}

	if (!CanCollect(Collector))
	{
		return false;
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("Pickup %s: Collected by %s"), *GetName(), *Collector->GetName());

	// Modify metric if configured
	if (bModifyMetric && !MetricKey.IsNone())
	{
		if (UUWSubsystem* Subsystem = UUWSubsystem::Get(this))
		{
			const float CurrentValue = Subsystem->GetWorldStateFloat(MetricKey);
			Subsystem->SetWorldStateFloat(MetricKey, CurrentValue + MetricValue);
		}
	}

	// Track one-time pickups
	if (bOneTimePerPlayer)
	{
		CollectedBy.Add(Collector);
	}

	// Fire events
	OnPickupCollected.Broadcast(this, Collector, Amount);
	K2_OnCollected(Collector);

	// Disable
	SetAvailable(false);
	CollectedTime = GetWorld()->GetTimeSeconds();
	CurrentRespawnCount++;

	return true;
}

void AUWPickup::ForceRespawn()
{
	SetAvailable(true);
	K2_OnRespawned();

	UE_LOG(LogUWObjects, Verbose, TEXT("Pickup %s: Respawned"), *GetName());
}

void AUWPickup::OnPickupOverlapBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (bIsAvailable && OtherActor && OtherActor->IsA(APawn::StaticClass()))
	{
		Collect(OtherActor);
	}
}

void AUWPickup::SetAvailable(bool bAvailable)
{
	bIsAvailable = bAvailable;

	if (PickupMesh)
	{
		PickupMesh->SetVisibility(bAvailable);
	}

	if (PickupCollision)
	{
		PickupCollision->SetCollisionEnabled(bAvailable ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
}

bool AUWPickup::CanCollect(AActor* Collector) const
{
	if (!bIsAvailable || !IsActive())
	{
		return false;
	}

	if (!Collector)
	{
		return false;
	}

	if (bOneTimePerPlayer && CollectedBy.Contains(Collector))
	{
		return false;
	}

	return true;
}
