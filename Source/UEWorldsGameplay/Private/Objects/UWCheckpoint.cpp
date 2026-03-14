// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWCheckpoint.h"
#include "Components/BoxComponent.h"
#include "Components/ArrowComponent.h"
#include "GameFramework/GameModeBase.h"
#include "UEWorldsGameplay.h"

AUWCheckpoint::AUWCheckpoint()
{
	PrimaryActorTick.bCanEverTick = false;

	// Create box collision
	CollisionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("CollisionBox"));
	CollisionBox->SetBoxExtent(BoxExtent);
	CollisionBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	CollisionBox->SetGenerateOverlapEvents(true);
	RootComponent = CollisionBox;

	// Create direction arrow
	DirectionArrow = CreateDefaultSubobject<UArrowComponent>(TEXT("DirectionArrow"));
	DirectionArrow->SetupAttachment(RootComponent);
	DirectionArrow->SetRelativeScale3D(FVector(2.0f, 2.0f, 2.0f));
	DirectionArrow->ArrowColor = FColor::Green;
	DirectionArrow->ArrowSize = 1.5f;

#if WITH_EDITORONLY_DATA
	DirectionArrow->bIsScreenSizeScaled = false;
#endif
}

void AUWCheckpoint::BeginPlay()
{
	Super::BeginPlay();

	if (CollisionBox)
	{
		CollisionBox->OnComponentBeginOverlap.AddDynamic(this, &AUWCheckpoint::OnBoxBeginOverlap);
	}

	// Auto-activate so overlaps are processed
	if (CurrentState == EUWPrimitiveState::Inactive)
	{
		Activate();
	}
}

void AUWCheckpoint::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (CollisionBox)
	{
		CollisionBox->SetBoxExtent(BoxExtent);
	}

	// Color the arrow differently for start/finish line
	if (DirectionArrow)
	{
		DirectionArrow->ArrowColor = bIsStartFinishLine ? FColor::Yellow : FColor::Green;
	}
}

FTransform AUWCheckpoint::GetRespawnTransform() const
{
	return GetActorTransform();
}

void AUWCheckpoint::OnBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == this || !IsActive())
	{
		return;
	}

	// Only track pawns (players/characters)
	APawn* Pawn = Cast<APawn>(OtherActor);
	if (!Pawn)
	{
		return;
	}

	UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("Checkpoint %d reached by %s"), CheckpointIndex, *OtherActor->GetName());

	// Broadcast delegate
	OnCheckpointReached.Broadcast(this, OtherActor, CheckpointIndex);
	K2_OnCheckpointReached(OtherActor);
}
