// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWArrowTrap.h"
#include "Components/StaticMeshComponent.h"
#include "Components/ArrowComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWArrowTrap::AUWArrowTrap()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	TrapMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TrapMesh"));
	TrapMesh->SetupAttachment(Root);
	TrapMesh->SetCollisionProfileName(TEXT("BlockAll"));

	LaunchDirectionArrow = CreateDefaultSubobject<UArrowComponent>(TEXT("LaunchDirectionArrow"));
	LaunchDirectionArrow->SetupAttachment(Root);
	LaunchDirectionArrow->SetRelativeRotation(FRotator::ZeroRotator);
	LaunchDirectionArrow->ArrowSize = 1.5f;
	LaunchDirectionArrow->ArrowLength = 150.0f;
	LaunchDirectionArrow->SetHiddenInGame(true);
}

void AUWArrowTrap::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority() && bAutoStart)
	{
		StartFiring();
	}
}

void AUWArrowTrap::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWArrowTrap, FiredCount);
	DOREPLIFETIME(AUWArrowTrap, bIsFiring);
}

void AUWArrowTrap::OnRep_IsFiring()
{
	// Client-side visual feedback (e.g., activate emitter)
}

void AUWArrowTrap::StartFiring()
{
	if (!HasAuthority())
	{
		return;
	}

	if (IsDisabled() || !IsActive())
	{
		return;
	}

	if (bIsFiring)
	{
		return;
	}

	// Check if we have a projectile class
	if (!ProjectileClass)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("ArrowTrap %s: No ProjectileClass set"), *GetName());
		return;
	}

	bIsFiring = true;

	// Fire first immediately, then on interval
	HandleFireTimer();
	GetWorldTimerManager().SetTimer(FireTimerHandle, this, &AUWArrowTrap::HandleFireTimer, FireInterval, true);

	UE_LOG(LogUWObjects, Verbose, TEXT("ArrowTrap %s: Started firing"), *GetName());
}

void AUWArrowTrap::StopFiring()
{
	if (!HasAuthority())
	{
		return;
	}

	if (!bIsFiring)
	{
		return;
	}

	bIsFiring = false;
	GetWorldTimerManager().ClearTimer(FireTimerHandle);

	UE_LOG(LogUWObjects, Verbose, TEXT("ArrowTrap %s: Stopped firing"), *GetName());
}

AActor* AUWArrowTrap::FireOnce()
{
	if (!HasAuthority())
	{
		return nullptr;
	}

	if (IsDisabled() || !IsActive())
	{
		return nullptr;
	}

	return SpawnProjectile();
}

void AUWArrowTrap::HandleFireTimer()
{
	// Check if we've reached the fire count limit
	if (FireCount >= 0 && FiredCount >= FireCount)
	{
		StopFiring();
		return;
	}

	SpawnProjectile();
}

AActor* AUWArrowTrap::SpawnProjectile()
{
	if (!ProjectileClass || !GetWorld())
	{
		return nullptr;
	}

	// Calculate spawn location and direction
	const FVector SpawnLocation = GetActorLocation() + GetActorRotation().RotateVector(LaunchDirection.GetSafeNormal() * 100.0f);
	const FRotator SpawnRotation = GetActorRotation().RotateVector(LaunchDirection).Rotation();

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = nullptr;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AActor* Projectile = GetWorld()->SpawnActor<AActor>(ProjectileClass, SpawnLocation, SpawnRotation, SpawnParams);
	if (!Projectile)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("ArrowTrap %s: Failed to spawn projectile"), *GetName());
		return nullptr;
	}

	// Try to set velocity via ProjectileMovementComponent
	if (UProjectileMovementComponent* ProjMovement = Projectile->FindComponentByClass<UProjectileMovementComponent>())
	{
		const FVector WorldDirection = GetActorRotation().RotateVector(LaunchDirection.GetSafeNormal());
		ProjMovement->Velocity = WorldDirection * ProjectileSpeed;
		ProjMovement->InitialSpeed = ProjectileSpeed;
		ProjMovement->MaxSpeed = ProjectileSpeed;
	}
	else
	{
		// Fallback: apply impulse to root primitive
		if (UPrimitiveComponent* PrimComp = Cast<UPrimitiveComponent>(Projectile->GetRootComponent()))
		{
			if (PrimComp->IsSimulatingPhysics())
			{
				const FVector WorldDirection = GetActorRotation().RotateVector(LaunchDirection.GetSafeNormal());
				PrimComp->AddImpulse(WorldDirection * ProjectileSpeed * PrimComp->GetMass());
			}
		}
	}

	FiredCount++;

	// Broadcast events
	OnProjectileFired.Broadcast(this, Projectile);
	K2_OnProjectileFired(Projectile);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Fired"));
	Payload.Value = static_cast<float>(FiredCount);
	Payload.Location = SpawnLocation;
	Payload.RelatedActor = Projectile;
	SendSignal(FName(TEXT("Fired")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("ArrowTrap %s: Fired projectile #%d"), *GetName(), FiredCount);

	return Projectile;
}

void AUWArrowTrap::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Start")) || SignalName == FName(TEXT("Activate")))
	{
		StartFiring();
	}
	else if (SignalName == FName(TEXT("Stop")) || SignalName == FName(TEXT("Deactivate")))
	{
		StopFiring();
	}
	else if (SignalName == FName(TEXT("Fire")) || SignalName == FName(TEXT("FireOnce")))
	{
		FireOnce();
	}
}

void AUWArrowTrap::Reset()
{
	Super::Reset();

	bIsFiring = false;
	FiredCount = 0;
	GetWorldTimerManager().ClearTimer(FireTimerHandle);

	if (HasAuthority() && bAutoStart)
	{
		StartFiring();
	}
}
