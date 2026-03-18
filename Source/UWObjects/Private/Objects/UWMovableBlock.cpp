// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWMovableBlock.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWMovableBlock::AUWMovableBlock()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	NetworkOptimizationComponent = CreateDefaultSubobject<UUWNetworkOptimizationComponent>(TEXT("NetworkOptimization"));
	NetworkOptimizationComponent->NetworkPreset = EUWNetworkPreset::MediumFrequency;

	BlockMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BlockMesh"));
	BlockMesh->SetupAttachment(Root);
	BlockMesh->SetMobility(EComponentMobility::Movable);
	BlockMesh->SetCollisionProfileName(TEXT("BlockAll"));
	BlockMesh->SetSimulatePhysics(false);

	SnapCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("SnapCollision"));
	SnapCollision->SetupAttachment(Root);
	SnapCollision->SetBoxExtent(FVector(50.0f, 50.0f, 50.0f));
	SnapCollision->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	SnapCollision->SetGenerateOverlapEvents(true);
}

void AUWMovableBlock::BeginPlay()
{
	Super::BeginPlay();

	OriginalLocation = GetActorLocation();
	TargetPosition = GetActorLocation();

	// Snap to grid on spawn if enabled
	if (bSnapToGrid)
	{
		SnapToGrid();
		OriginalLocation = GetActorLocation();
		TargetPosition = GetActorLocation();
	}
}

void AUWMovableBlock::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bHasTarget)
	{
		UpdateMovement(DeltaTime);
	}
}

void AUWMovableBlock::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWMovableBlock, bIsBeingMoved);
}

void AUWMovableBlock::OnRep_IsBeingMoved()
{
	// Client-side: could trigger visual effects during movement
}

FVector AUWMovableBlock::NormalizeToCardinal(const FVector& Direction) const
{
	// Project to XY plane and find the dominant axis
	const float AbsX = FMath::Abs(Direction.X);
	const float AbsY = FMath::Abs(Direction.Y);

	if (AbsX >= AbsY)
	{
		return FVector(FMath::Sign(Direction.X), 0.0f, 0.0f);
	}
	else
	{
		return FVector(0.0f, FMath::Sign(Direction.Y), 0.0f);
	}
}

bool AUWMovableBlock::CanMoveInDirection(const FVector& Direction) const
{
	if (!GetWorld())
	{
		return false;
	}

	const FVector Start = GetActorLocation();
	const FVector End = Start + Direction * GridSize;

	// Line trace to check for blocking geometry or other blocks
	FHitResult HitResult;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	const bool bHit = GetWorld()->LineTraceSingleByChannel(
		HitResult,
		Start,
		End,
		ECC_WorldStatic,
		QueryParams
	);

	if (bHit)
	{
		// Check if the hit is close enough to block (within one grid unit)
		if (HitResult.Distance < GridSize * 0.9f)
		{
			UE_LOG(LogUWObjects, Verbose, TEXT("MovableBlock %s: Blocked by %s at distance %.1f"),
				*GetName(),
				HitResult.GetActor() ? *HitResult.GetActor()->GetName() : TEXT("World"),
				HitResult.Distance);
			return false;
		}
	}

	// Also check with a wider trace (box trace) for more reliable collision
	FHitResult BoxHitResult;
	const FVector HalfExtent = FVector(GridSize * 0.4f, GridSize * 0.4f, GridSize * 0.4f);

	const bool bBoxHit = GetWorld()->SweepSingleByChannel(
		BoxHitResult,
		Start,
		End,
		FQuat::Identity,
		ECC_WorldStatic,
		FCollisionShape::MakeBox(HalfExtent),
		QueryParams
	);

	if (bBoxHit && BoxHitResult.Distance < GridSize * 0.9f)
	{
		return false;
	}

	return true;
}

bool AUWMovableBlock::WouldExceedMaxDistance(const FVector& NewPosition) const
{
	if (MaxPushDistance <= 0.0f)
	{
		return false; // unlimited
	}

	const float Distance = FVector::Distance(OriginalLocation, NewPosition);
	return Distance > MaxPushDistance;
}

bool AUWMovableBlock::TryPush(AActor* Pusher, FVector Direction)
{
	if (!Pusher)
	{
		return false;
	}

	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	// Cannot push while already moving
	if (bIsBeingMoved)
	{
		return false;
	}

	// Normalize to cardinal direction
	const FVector CardinalDir = NormalizeToCardinal(Direction);

	if (CardinalDir.IsNearlyZero())
	{
		return false;
	}

	// Check if the path is clear
	if (!CanMoveInDirection(CardinalDir))
	{
		return false;
	}

	// Calculate target position
	FVector NewTarget = GetActorLocation() + CardinalDir * GridSize;

	// Snap target to grid
	if (bSnapToGrid)
	{
		NewTarget.X = FMath::RoundToFloat(NewTarget.X / GridSize) * GridSize;
		NewTarget.Y = FMath::RoundToFloat(NewTarget.Y / GridSize) * GridSize;
		// Preserve Z — blocks slide on the ground plane
	}

	// Check max distance
	if (WouldExceedMaxDistance(NewTarget))
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("MovableBlock %s: Push would exceed max distance (%.0f)"),
			*GetName(), MaxPushDistance);
		return false;
	}

	// Begin movement
	TargetPosition = NewTarget;
	bHasTarget = true;
	bIsBeingMoved = true;

	OnBlockPushed.Broadcast(this, Pusher, CardinalDir);
	K2_OnBlockPushed(Pusher, CardinalDir);

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("BlockPushed"));
	Payload.bBoolValue = true;
	Payload.Location = CardinalDir;
	Payload.RelatedActor = Pusher;
	SendSignal(FName(TEXT("BlockPushed")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("MovableBlock %s: Pushed by %s in direction %s"),
		*GetName(), *Pusher->GetName(), *CardinalDir.ToString());

	return true;
}

bool AUWMovableBlock::TryPull(AActor* Puller)
{
	if (!Puller)
	{
		return false;
	}

	if (!bCanBePulled)
	{
		return false;
	}

	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	if (bIsBeingMoved)
	{
		return false;
	}

	// Pull direction is from block toward puller
	const FVector PullDirection = (Puller->GetActorLocation() - GetActorLocation()).GetSafeNormal();
	const FVector CardinalDir = NormalizeToCardinal(PullDirection);

	if (CardinalDir.IsNearlyZero())
	{
		return false;
	}

	if (!CanMoveInDirection(CardinalDir))
	{
		return false;
	}

	FVector NewTarget = GetActorLocation() + CardinalDir * GridSize;

	if (bSnapToGrid)
	{
		NewTarget.X = FMath::RoundToFloat(NewTarget.X / GridSize) * GridSize;
		NewTarget.Y = FMath::RoundToFloat(NewTarget.Y / GridSize) * GridSize;
	}

	if (WouldExceedMaxDistance(NewTarget))
	{
		return false;
	}

	TargetPosition = NewTarget;
	bHasTarget = true;
	bIsBeingMoved = true;

	OnBlockPushed.Broadcast(this, Puller, CardinalDir);
	K2_OnBlockPushed(Puller, CardinalDir);

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("BlockPulled"));
	Payload.bBoolValue = true;
	Payload.Location = CardinalDir;
	Payload.RelatedActor = Puller;
	SendSignal(FName(TEXT("BlockPulled")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("MovableBlock %s: Pulled by %s in direction %s"),
		*GetName(), *Puller->GetName(), *CardinalDir.ToString());

	return true;
}

void AUWMovableBlock::SnapToGrid()
{
	FVector Location = GetActorLocation();
	Location.X = FMath::RoundToFloat(Location.X / GridSize) * GridSize;
	Location.Y = FMath::RoundToFloat(Location.Y / GridSize) * GridSize;
	SetActorLocation(Location);

	OnBlockSnapped.Broadcast(this);
	K2_OnBlockSnapped();
}

FIntVector AUWMovableBlock::GetGridPosition() const
{
	const FVector Location = GetActorLocation();
	return FIntVector(
		FMath::RoundToInt(Location.X / GridSize),
		FMath::RoundToInt(Location.Y / GridSize),
		FMath::RoundToInt(Location.Z / GridSize)
	);
}

void AUWMovableBlock::UpdateMovement(float DeltaTime)
{
	const FVector CurrentLocation = GetActorLocation();
	const float DistanceToTarget = FVector::Distance(CurrentLocation, TargetPosition);

	if (DistanceToTarget < 1.0f)
	{
		// Arrived at target
		SetActorLocation(TargetPosition);
		bHasTarget = false;
		bIsBeingMoved = false;

		if (bSnapToGrid)
		{
			OnBlockSnapped.Broadcast(this);
			K2_OnBlockSnapped();
		}

		return;
	}

	// Smooth interpolation toward target
	const FVector Direction = (TargetPosition - CurrentLocation).GetSafeNormal();
	const float MoveDistance = FMath::Min(PushSpeed * DeltaTime, DistanceToTarget);
	const FVector NewLocation = CurrentLocation + Direction * MoveDistance;
	SetActorLocation(NewLocation);
}

void AUWMovableBlock::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Push")))
	{
		TryPush(Sender, Payload.Location);
	}
	else if (SignalName == FName(TEXT("Pull")))
	{
		if (Sender)
		{
			TryPull(Sender);
		}
	}
	else if (SignalName == FName(TEXT("SnapToGrid")))
	{
		SnapToGrid();
	}
	else if (SignalName == FName(TEXT("Reset")))
	{
		Reset();
	}
}

void AUWMovableBlock::Reset()
{
	Super::Reset();

	bHasTarget = false;
	bIsBeingMoved = false;
	TargetPosition = OriginalLocation;
	SetActorLocation(OriginalLocation);
}
