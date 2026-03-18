// Copyright NALWorlds Team. All Rights Reserved.

#include "BattleRoyale/UWAirDrop.h"
#include "Inventory/UWLootTable.h"
#include "Inventory/UWInventoryTypes.h"
#include "Inventory/UWItem.h"
#include "Net/UnrealNetwork.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"

DEFINE_LOG_CATEGORY(LogUWBRAirDrop);

AUWAirDrop::AUWAirDrop()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;

	// Crate mesh (root)
	CrateMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CrateMesh"));
	RootComponent = CrateMesh;
	CrateMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	CrateMesh->SetCollisionResponseToAllChannels(ECR_Block);
	CrateMesh->SetSimulatePhysics(false);

	// Parachute mesh (attached above crate)
	ParachuteMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ParachuteMesh"));
	ParachuteMesh->SetupAttachment(RootComponent);
	ParachuteMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 200.0f));
	ParachuteMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ParachuteMesh->SetVisibility(false);

	// Interaction range
	InteractionRange = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionRange"));
	InteractionRange->SetupAttachment(RootComponent);
	InteractionRange->SetSphereRadius(250.0f);
	InteractionRange->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionRange->SetCollisionResponseToAllChannels(ECR_Overlap);
}

void AUWAirDrop::BeginPlay()
{
	Super::BeginPlay();
}

void AUWAirDrop::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWAirDrop, CurrentState);
	DOREPLIFETIME(AUWAirDrop, ContainedLoot);
}

void AUWAirDrop::InitiateDrop(FVector InDropTarget)
{
	if (!HasAuthority())
	{
		return;
	}

	DropTarget = InDropTarget;

	// Compute the ground Z at the target for landing
	TargetGroundZ = TraceGroundZ(InDropTarget);

	// Set the crate to fly altitude
	FVector CurrentLocation = GetActorLocation();
	CurrentLocation.Z = TargetGroundZ + FlyAltitude;
	SetActorLocation(CurrentLocation);

	// Compute 2D fly direction toward target
	FVector ToTarget = InDropTarget - CurrentLocation;
	ToTarget.Z = 0.0f;
	float Distance2D = ToTarget.Size();
	if (Distance2D > KINDA_SMALL_NUMBER)
	{
		FlyDirection = ToTarget.GetSafeNormal();
	}
	else
	{
		// Already above target, skip to descending
		FlyDirection = FVector::ZeroVector;
	}

	SetState(EUWAirDropState::Flying);

	// Show parachute during flying phase (it'll be visible as it approaches)
	ParachuteMesh->SetVisibility(true);

	UE_LOG(LogUWBRAirDrop, Log, TEXT("AirDrop [%s]: Initiated drop to (%s). Fly altitude: %.0f, ground Z: %.0f, distance: %.0f"),
		*GetName(), *InDropTarget.ToString(), FlyAltitude, TargetGroundZ, Distance2D);

	OnDropInitiated.Broadcast(InDropTarget);
}

void AUWAirDrop::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority())
	{
		return;
	}

	FVector CurrentLocation = GetActorLocation();

	switch (CurrentState)
	{
	case EUWAirDropState::Flying:
	{
		// Move horizontally toward the drop target
		FVector TargetXY(DropTarget.X, DropTarget.Y, CurrentLocation.Z);
		FVector ToTarget = TargetXY - CurrentLocation;
		ToTarget.Z = 0.0f;
		float Distance2D = ToTarget.Size();

		if (Distance2D <= DescentTriggerDistance)
		{
			// Snap X/Y to target position
			CurrentLocation.X = DropTarget.X;
			CurrentLocation.Y = DropTarget.Y;
			SetActorLocation(CurrentLocation);

			// Transition to descent
			SetState(EUWAirDropState::Descending);

			UE_LOG(LogUWBRAirDrop, Log, TEXT("AirDrop [%s]: Above target. Descending from Z=%.0f to Z=%.0f at %.0f u/s."),
				*GetName(), CurrentLocation.Z, TargetGroundZ, DescentSpeed);
		}
		else
		{
			// Continue flying
			FVector Movement = FlyDirection * FlySpeed * DeltaTime;
			// Don't overshoot
			if (Movement.Size2D() > Distance2D)
			{
				CurrentLocation.X = DropTarget.X;
				CurrentLocation.Y = DropTarget.Y;
			}
			else
			{
				CurrentLocation += Movement;
			}
			SetActorLocation(CurrentLocation);
		}
		break;
	}

	case EUWAirDropState::Descending:
	{
		// Descend at DescentSpeed
		float DescendDelta = DescentSpeed * DeltaTime;
		CurrentLocation.Z -= DescendDelta;

		// Add a gentle sway during descent for visual interest
		float SwayAmount = 20.0f;
		float SwayFrequency = 0.5f;
		float GameTime = GetWorld()->GetTimeSeconds();
		float SwayX = FMath::Sin(GameTime * SwayFrequency * 2.0f * PI) * SwayAmount * DeltaTime;
		float SwayY = FMath::Cos(GameTime * SwayFrequency * 1.5f * PI) * SwayAmount * DeltaTime;
		CurrentLocation.X += SwayX;
		CurrentLocation.Y += SwayY;

		if (CurrentLocation.Z <= TargetGroundZ + 50.0f) // 50 units above ground (half crate height)
		{
			CurrentLocation.Z = TargetGroundZ + 50.0f;
			SetActorLocation(CurrentLocation);

			// Landing
			SetState(EUWAirDropState::Landed);

			// Hide parachute
			ParachuteMesh->SetVisibility(false);

			// Enable physics on the crate so it settles
			CrateMesh->SetSimulatePhysics(false);

			bSignalFlareActive = true;

			UE_LOG(LogUWBRAirDrop, Log, TEXT("AirDrop [%s]: Landed at (%s). Signal flare active."),
				*GetName(), *CurrentLocation.ToString());

			OnAirDropLanded.Broadcast(CurrentLocation);
		}
		else
		{
			SetActorLocation(CurrentLocation);
		}
		break;
	}

	case EUWAirDropState::Landed:
		// Waiting for player interaction — nothing to tick
		break;

	case EUWAirDropState::Opened:
		// Crate has been opened — nothing to tick
		break;

	case EUWAirDropState::Empty:
		// Nothing to do
		break;
	}
}

bool AUWAirDrop::OpenCrate(APawn* InOpener)
{
	if (!HasAuthority())
	{
		return false;
	}

	if (CurrentState != EUWAirDropState::Landed)
	{
		UE_LOG(LogUWBRAirDrop, Warning, TEXT("AirDrop [%s]: Cannot open — state is %d (expected Landed)."),
			*GetName(), static_cast<int32>(CurrentState));
		return false;
	}

	SetState(EUWAirDropState::Opened);

	// Generate and spawn loot
	GenerateLoot();

	UE_LOG(LogUWBRAirDrop, Log, TEXT("AirDrop [%s]: Opened by %s. Spawned %d loot items."),
		*GetName(),
		InOpener ? *InOpener->GetName() : TEXT("Unknown"),
		ContainedLoot.Num());

	OnCrateOpened.Broadcast(InOpener);

	// If no loot was generated, mark as empty immediately
	if (ContainedLoot.Num() == 0)
	{
		SetState(EUWAirDropState::Empty);
		OnCrateEmpty.Broadcast();
	}

	return true;
}

void AUWAirDrop::GenerateLoot()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	ContainedLoot.Empty();

	TArray<FVector> SpawnLocations;

	// Pre-compute spawn locations in a circle around the crate
	FVector CrateLocation = GetActorLocation();
	for (int32 i = 0; i < NumItems; ++i)
	{
		float Angle = (static_cast<float>(i) / static_cast<float>(NumItems)) * 2.0f * PI;
		FVector Offset(
			FMath::Cos(Angle) * LootSpawnRadius,
			FMath::Sin(Angle) * LootSpawnRadius,
			50.0f // Slightly above ground
		);
		SpawnLocations.Add(CrateLocation + Offset);
	}

	// Use loot table if available
	if (LootTable)
	{
		// Generate loot stacks from the loot table
		// Override the roll count to match our desired NumItems
		TArray<FUWItemStack> LootStacks = LootTable->GenerateLoot(0, 1.0f);

		// If the loot table produced items, spawn them
		int32 ItemIndex = 0;
		for (const FUWItemStack& Stack : LootStacks)
		{
			if (!Stack.IsValid())
			{
				continue;
			}
			if (ItemIndex >= NumItems)
			{
				break;
			}

			// Record the item tag for ContainedLoot
			if (Stack.Item && Stack.Item->ItemTags.Num() > 0)
			{
				for (const FGameplayTag& Tag : Stack.Item->ItemTags)
				{
					ContainedLoot.Add(Tag);
					break; // Just the first tag per item
				}
			}

			// Spawn a pickup actor at the computed location
			FVector SpawnLoc = SpawnLocations[ItemIndex];
			FRotator SpawnRot = FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f);
			FActorSpawnParameters SpawnParams;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

			TSubclassOf<AActor> ClassToSpawn = PickupClass;
			if (!ClassToSpawn)
			{
				// Fall back to AUWPickup if available (loaded by string to avoid hard dep if not linked)
				static UClass* FallbackPickupClass = FindObject<UClass>(nullptr, TEXT("/Script/UWObjects.UWPickup"));
				if (FallbackPickupClass)
				{
					ClassToSpawn = FallbackPickupClass;
				}
			}

			if (ClassToSpawn)
			{
				AActor* SpawnedPickup = World->SpawnActor<AActor>(ClassToSpawn, SpawnLoc, SpawnRot, SpawnParams);
				if (SpawnedPickup)
				{
					UE_LOG(LogUWBRAirDrop, Verbose, TEXT("AirDrop [%s]: Spawned pickup [%s] at (%s)."),
						*GetName(), *SpawnedPickup->GetName(), *SpawnLoc.ToString());
				}
			}
			else
			{
				UE_LOG(LogUWBRAirDrop, Warning, TEXT("AirDrop [%s]: No pickup class available to spawn loot item %d."),
					*GetName(), ItemIndex);
			}

			ItemIndex++;
		}

		// If loot table didn't produce enough items, we can roll again
		int32 AttemptsRemaining = 3;
		while (ItemIndex < NumItems && AttemptsRemaining > 0)
		{
			TArray<FUWItemStack> MoreStacks = LootTable->GenerateLoot(0, 1.0f);
			for (const FUWItemStack& Stack : MoreStacks)
			{
				if (!Stack.IsValid() || ItemIndex >= NumItems)
				{
					break;
				}

				if (Stack.Item && Stack.Item->ItemTags.Num() > 0)
				{
					for (const FGameplayTag& Tag : Stack.Item->ItemTags)
					{
						ContainedLoot.Add(Tag);
						break;
					}
				}

				FVector SpawnLoc = SpawnLocations[ItemIndex];
				FRotator SpawnRot = FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f);
				FActorSpawnParameters SpawnParams;
				SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

				TSubclassOf<AActor> ClassToSpawn = PickupClass;
				if (!ClassToSpawn)
				{
					static UClass* FallbackPickupClass = FindObject<UClass>(nullptr, TEXT("/Script/UWObjects.UWPickup"));
					if (FallbackPickupClass)
					{
						ClassToSpawn = FallbackPickupClass;
					}
				}

				if (ClassToSpawn)
				{
					AActor* SpawnedPickup = World->SpawnActor<AActor>(ClassToSpawn, SpawnLoc, SpawnRot, SpawnParams);
					if (SpawnedPickup)
					{
						UE_LOG(LogUWBRAirDrop, Verbose, TEXT("AirDrop [%s]: Spawned extra pickup [%s] at (%s)."),
							*GetName(), *SpawnedPickup->GetName(), *SpawnLoc.ToString());
					}
				}

				ItemIndex++;
			}
			AttemptsRemaining--;
		}

		UE_LOG(LogUWBRAirDrop, Log, TEXT("AirDrop [%s]: Generated %d/%d items from loot table '%s'."),
			*GetName(), ItemIndex, NumItems,
			*LootTable->TableName.ToString());
	}
	else
	{
		// No loot table — spawn empty pickup actors as placeholders
		UE_LOG(LogUWBRAirDrop, Warning, TEXT("AirDrop [%s]: No LootTable assigned. Spawning %d empty pickups."),
			*GetName(), NumItems);

		for (int32 i = 0; i < NumItems; ++i)
		{
			TSubclassOf<AActor> ClassToSpawn = PickupClass;
			if (!ClassToSpawn)
			{
				static UClass* FallbackPickupClass = FindObject<UClass>(nullptr, TEXT("/Script/UWObjects.UWPickup"));
				if (FallbackPickupClass)
				{
					ClassToSpawn = FallbackPickupClass;
				}
			}

			if (ClassToSpawn)
			{
				FVector SpawnLoc = SpawnLocations[i];
				FRotator SpawnRot = FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f);
				FActorSpawnParameters SpawnParams;
				SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

				World->SpawnActor<AActor>(ClassToSpawn, SpawnLoc, SpawnRot, SpawnParams);
			}
		}
	}
}

void AUWAirDrop::SetState(EUWAirDropState InNewState)
{
	if (CurrentState == InNewState)
	{
		return;
	}
	CurrentState = InNewState;
}

void AUWAirDrop::OnRep_State()
{
	// Client-side cosmetic updates based on state
	switch (CurrentState)
	{
	case EUWAirDropState::Flying:
		ParachuteMesh->SetVisibility(true);
		break;

	case EUWAirDropState::Descending:
		ParachuteMesh->SetVisibility(true);
		break;

	case EUWAirDropState::Landed:
		ParachuteMesh->SetVisibility(false);
		break;

	case EUWAirDropState::Opened:
		ParachuteMesh->SetVisibility(false);
		break;

	case EUWAirDropState::Empty:
		ParachuteMesh->SetVisibility(false);
		break;
	}
}

float AUWAirDrop::TraceGroundZ(const FVector& InLocation) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return InLocation.Z;
	}

	FVector TraceStart(InLocation.X, InLocation.Y, InLocation.Z + FlyAltitude + 1000.0f);
	FVector TraceEnd(InLocation.X, InLocation.Y, InLocation.Z - 100000.0f);

	FHitResult HitResult;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);
	QueryParams.bTraceComplex = false;

	if (World->LineTraceSingleByChannel(HitResult, TraceStart, TraceEnd, ECC_WorldStatic, QueryParams))
	{
		return HitResult.Location.Z;
	}

	// Fallback: return the target Z
	return InLocation.Z;
}
