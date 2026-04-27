// Copyright NALWorlds Team. All Rights Reserved.

#include "MOBA/UWWardVolume.h"

#include "Components/SphereComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AUWWardVolume::AUWWardVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	VisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("VisionSphere"));
	if (VisionSphere)
	{
		VisionSphere->SetSphereRadius(VisionRadius);
		VisionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		RootComponent = VisionSphere;
	}
}

void AUWWardVolume::BeginPlay()
{
	Super::BeginPlay();

	if (!HasAuthority())
	{
		return;
	}

	// Sync the visual sphere with config (designer may have changed VisionRadius).
	if (VisionSphere)
	{
		VisionSphere->SetSphereRadius(VisionRadius);
	}

	// Schedule self-destruction.
	if (UWorld* World = GetWorld())
	{
		bExpiresAtTime = World->GetTimeSeconds() + LifetimeSeconds;

		World->GetTimerManager().SetTimer(ExpiryTimer, FTimerDelegate::CreateLambda([WeakSelf = TWeakObjectPtr<AUWWardVolume>(this)]()
		{
			if (WeakSelf.IsValid())
			{
				WeakSelf->Destroy();
			}
		}), LifetimeSeconds, /*bLoop=*/false);
	}

	// TODO[STUB:agent] Auto-register with UWMOBASubsystem here once the
	// subsystem registers a "OnWardCreated" delegate or exposes a global
	// accessor.  For now the ward is queryable via TActorIterator<AUWWardVolume>.
}

void AUWWardVolume::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(AUWWardVolume, PlacingTeamID, COND_InitialOnly);
	DOREPLIFETIME(AUWWardVolume, bExpiresAtTime);
}

TArray<AActor*> AUWWardVolume::GetVisibleActors() const
{
	TArray<AActor*> Results;

	UWorld* World = GetWorld();
	if (!World)
	{
		return Results;
	}

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WardVolumeQuery), /*bTraceComplex=*/false);
	Params.AddIgnoredActor(this);

	const FCollisionShape Shape = FCollisionShape::MakeSphere(VisionRadius);
	if (World->OverlapMultiByChannel(Overlaps, GetActorLocation(), FQuat::Identity, ECC_Pawn, Shape, Params))
	{
		Results.Reserve(Overlaps.Num());
		for (const FOverlapResult& Overlap : Overlaps)
		{
			if (AActor* Actor = Overlap.GetActor())
			{
				Results.AddUnique(Actor);
			}
		}
	}

	return Results;
}
