// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWDestructibleObject.h"
#include "Components/StaticMeshComponent.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "Net/UnrealNetwork.h"
#include "UEWorldsGameplay.h"

AUWDestructibleObject::AUWDestructibleObject()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	NetworkOptimizationComponent = CreateDefaultSubobject<UUWNetworkOptimizationComponent>(TEXT("NetworkOptimization"));
	NetworkOptimizationComponent->NetworkPreset = EUWNetworkPreset::MediumFrequency;

	IntactMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("IntactMesh"));
	RootComponent = IntactMesh;

	DestroyedMesh = CreateDefaultSubobject<UGeometryCollectionComponent>(TEXT("DestroyedMesh"));
	DestroyedMesh->SetupAttachment(RootComponent);
	DestroyedMesh->SetVisibility(false);
	DestroyedMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AUWDestructibleObject::BeginPlay()
{
	Super::BeginPlay();

	CurrentHealth = MaxHealth;
}

void AUWDestructibleObject::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWDestructibleObject, CurrentHealth);
}

void AUWDestructibleObject::OnRep_CurrentHealth()
{
	if (CurrentHealth <= 0.0f && !bIsBroken)
	{
		// Client-side visual destruction
		SwapMeshes();
		bIsBroken = true;
	}
}

float AUWDestructibleObject::ApplyDamage_Implementation(const FUWDamageContext& Context)
{
	if (!HasAuthority() || bIsBroken || !IsActive())
	{
		return 0.0f;
	}

	const float Resistance = GetResistance(Context.DamageType);
	const float FinalDamage = FMath::Max(Context.BaseDamage * (1.0f - Resistance), 0.0f);

	CurrentHealth = FMath::Max(CurrentHealth - FinalDamage, 0.0f);

	UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("Destructible %s: Took %.1f damage (%.1f remaining)"),
		*GetName(), FinalDamage, CurrentHealth);

	K2_OnDamageTaken(FinalDamage, CurrentHealth);

	if (CurrentHealth <= 0.0f)
	{
		Break(Context);
	}

	return FinalDamage;
}

float AUWDestructibleObject::GetResistance_Implementation(FGameplayTag DamageType) const
{
	return 0.0f;
}

void AUWDestructibleObject::Break(const FUWDamageContext& FinalHit)
{
	if (bIsBroken)
	{
		return;
	}

	bIsBroken = true;
	CurrentHealth = 0.0f;

	SwapMeshes();
	SpawnDrops();

	// Broadcast delegate
	OnObjectDestroyed.Broadcast(this, FinalHit);
	K2_OnDestroyed(FinalHit);

	// Send signal to connected primitives
	FUWSignalPayload Payload;
	Payload.SignalName = TEXT("Destroyed");
	Payload.RelatedActor = FinalHit.Instigator.Get();
	Payload.Value = FinalHit.BaseDamage;
	Payload.Location = FinalHit.HitLocation;
	SendSignal(TEXT("Destroyed"), Payload);

	UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("Destructible %s: Destroyed"), *GetName());
}

void AUWDestructibleObject::SwapMeshes()
{
	if (IntactMesh)
	{
		IntactMesh->SetVisibility(false);
		IntactMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	if (DestroyedMesh)
	{
		DestroyedMesh->SetVisibility(true);
		DestroyedMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
}

void AUWDestructibleObject::SpawnDrops()
{
	if (!HasAuthority())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector SpawnLocation = GetActorLocation();
	const FRotator SpawnRotation = GetActorRotation();

	for (const TSubclassOf<AActor>& DropClass : DropsOnBreak)
	{
		if (!DropClass)
		{
			continue;
		}

		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

		AActor* SpawnedDrop = World->SpawnActor<AActor>(DropClass, SpawnLocation, SpawnRotation, SpawnParams);
		if (SpawnedDrop)
		{
			UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("Destructible %s: Spawned drop %s"),
				*GetName(), *SpawnedDrop->GetName());
		}
	}
}
