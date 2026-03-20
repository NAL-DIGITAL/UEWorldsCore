// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWBoostPickup.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/UWBoostComponent.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UWObjects.h"

AUWBoostPickup::AUWBoostPickup()
{
	bReplicates = true;

	// Pickup mesh — visual indicator
	PickupMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PickupMesh"));
	RootComponent = PickupMesh;
	PickupMesh->SetCollisionProfileName(TEXT("NoCollision"));

	// Collection range — overlap detection
	CollectionRange = CreateDefaultSubobject<USphereComponent>(TEXT("CollectionRange"));
	CollectionRange->SetupAttachment(PickupMesh);
	CollectionRange->SetSphereRadius(120.0f);
	CollectionRange->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	CollectionRange->SetGenerateOverlapEvents(true);
}

void AUWBoostPickup::BeginPlay()
{
	Super::BeginPlay();

	CollectionRange->OnComponentBeginOverlap.AddDynamic(this, &AUWBoostPickup::OnPickupOverlap);
}

void AUWBoostPickup::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWBoostPickup, bIsAvailable);
}

void AUWBoostPickup::OnPickupOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (!HasAuthority() || !bIsAvailable)
	{
		return;
	}

	APawn* Pawn = Cast<APawn>(OtherActor);
	if (!Pawn)
	{
		return;
	}

	UUWBoostComponent* BoostComp = Pawn->FindComponentByClass<UUWBoostComponent>();
	if (!BoostComp)
	{
		return;
	}

	if (bRequireNotFull && BoostComp->GetBoostPercent() >= 1.0f)
	{
		return;
	}

	Collect(Pawn);
}

void AUWBoostPickup::Collect(APawn* Collector)
{
	UUWBoostComponent* BoostComp = Collector->FindComponentByClass<UUWBoostComponent>();
	if (!BoostComp)
	{
		return;
	}

	if (bFullBoost)
	{
		BoostComp->FillBoost();
	}
	else
	{
		BoostComp->AddBoost(BoostAmount);
	}

	// Deactivate pickup
	bIsAvailable = false;
	PickupMesh->SetVisibility(false);
	CollectionRange->SetGenerateOverlapEvents(false);

	// Send signal to connected primitives
	FUWSignalPayload Signal;
	Signal.SignalName = FName("BoostCollected");
	Signal.RelatedActor = Collector;
	Signal.Value = bFullBoost ? 100.0f : BoostAmount;
	SendSignal(FName("BoostCollected"), Signal);

	OnBoostCollected.Broadcast(this, Collector);

	UE_LOG(LogUWObjects, Verbose, TEXT("BoostPickup %s: Collected by %s (%.0f boost)"),
		*GetName(), *Collector->GetName(), bFullBoost ? 100.0f : BoostAmount);

	// Schedule respawn
	GetWorldTimerManager().SetTimer(RespawnTimer, this, &AUWBoostPickup::Respawn, RespawnTime, false);
}

void AUWBoostPickup::Respawn()
{
	bIsAvailable = true;
	PickupMesh->SetVisibility(true);
	CollectionRange->SetGenerateOverlapEvents(true);

	UE_LOG(LogUWObjects, Verbose, TEXT("BoostPickup %s: Respawned"), *GetName());
}
