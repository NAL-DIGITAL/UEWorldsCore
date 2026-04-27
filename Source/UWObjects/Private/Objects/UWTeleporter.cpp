// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWTeleporter.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UWObjects.h"

AUWTeleporter::AUWTeleporter()
{
	PrimaryActorTick.bCanEverTick = false;

	NetworkOptimizationComponent = CreateDefaultSubobject<UUWNetworkOptimizationComponent>(TEXT("NetworkOptimization"));
	NetworkOptimizationComponent->NetworkPreset = EUWNetworkPreset::LowFrequency;

	TeleportVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("TeleportVolume"));
	RootComponent = TeleportVolume;
	TeleportVolume->SetBoxExtent(FVector(100.0f, 100.0f, 100.0f));
	TeleportVolume->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	TeleportVolume->OnComponentBeginOverlap.AddDynamic(this, &AUWTeleporter::OnTeleportOverlapBegin);

	TeleporterMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TeleporterMesh"));
	TeleporterMesh->SetupAttachment(TeleportVolume);
	TeleporterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ArrivalPoint = CreateDefaultSubobject<USceneComponent>(TEXT("ArrivalPoint"));
	ArrivalPoint->SetupAttachment(TeleportVolume);
	ArrivalPoint->SetRelativeLocation(FVector(0.0f, 0.0f, 50.0f));
}

void AUWTeleporter::BeginPlay()
{
	Super::BeginPlay();
}

FTransform AUWTeleporter::GetDestination() const
{
	// Check linked teleporter first
	if (!LinkedTeleporter.IsNull())
	{
		if (AUWTeleporter* Linked = LinkedTeleporter.Get())
		{
			if (Linked->ArrivalPoint)
			{
				return Linked->ArrivalPoint->GetComponentTransform();
			}
			return Linked->GetActorTransform();
		}
	}

	// Use destination transform
	return DestinationTransform;
}

bool AUWTeleporter::CanTeleport(AActor* Actor) const
{
	if (!Actor || !IsActive())
	{
		return false;
	}

	if (IsOnCooldown(Actor))
	{
		return false;
	}

	if (TeleportingActors.Contains(Actor))
	{
		return false;
	}

	if (!PassesFilter(Actor))
	{
		return false;
	}

	return true;
}

bool AUWTeleporter::IsOnCooldown(AActor* Actor) const
{
	if (!Actor || Cooldown <= 0.0f)
	{
		return false;
	}

	const float* LastTeleportTime = CooldownMap.Find(Actor);
	if (!LastTeleportTime)
	{
		return false;
	}

	return (GetWorld()->GetTimeSeconds() - *LastTeleportTime) < Cooldown;
}

bool AUWTeleporter::TeleportActor(AActor* Actor)
{
	// Purge stale entries from destroyed actors
	for (auto It = CooldownMap.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = TeleportingActors.CreateIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			It.RemoveCurrent();
		}
	}

	if (!CanTeleport(Actor))
	{
		return false;
	}

	const FTransform Destination = GetDestination();

	// Pre-teleport event
	OnPreTeleport.Broadcast(this, Actor, Destination.GetLocation());

	if (!K2_OnPreTeleport(Actor))
	{
		return false;
	}

	// Execute teleport based on mode
	switch (TeleportMode)
	{
	case EUWTeleportMode::Instant:
		ExecuteTeleport(Actor, Destination);
		break;

	case EUWTeleportMode::Fade:
		ExecuteFadeTeleport(Actor, Destination);
		break;

	case EUWTeleportMode::Portal:
	case EUWTeleportMode::Custom:
		TeleportingActors.Add(Actor);
		K2_CustomTeleportTransition(Actor, Destination);
		break;
	}

	return true;
}

void AUWTeleporter::ExecuteTeleport(AActor* Actor, const FTransform& Destination)
{
	if (!Actor)
	{
		return;
	}

	TeleportingActors.Add(Actor);

	FVector DestLocation = Destination.GetLocation();
	FRotator DestRotation = bPreserveRotation ? Actor->GetActorRotation() : Destination.GetRotation().Rotator();

	// Preserve velocity if configured
	FVector Velocity = FVector::ZeroVector;
	if (bPreserveVelocity)
	{
		if (UPrimitiveComponent* PrimComp = Cast<UPrimitiveComponent>(Actor->GetRootComponent()))
		{
			Velocity = PrimComp->GetPhysicsLinearVelocity();
		}
	}

	// Teleport
	Actor->TeleportTo(DestLocation, DestRotation, false, true);

	// Restore velocity
	if (bPreserveVelocity && !Velocity.IsNearlyZero())
	{
		if (UPrimitiveComponent* PrimComp = Cast<UPrimitiveComponent>(Actor->GetRootComponent()))
		{
			PrimComp->SetPhysicsLinearVelocity(Velocity);
		}
	}

	// Apply cooldown
	ApplyCooldown(Actor);

	// Post-teleport event
	OnPostTeleport.Broadcast(this, Actor, DestLocation);
	K2_OnPostTeleport(Actor);

	TeleportingActors.Remove(Actor);

	UE_LOG(LogUWObjects, Verbose, TEXT("Teleporter %s: Teleported %s to %s"),
		*GetName(), *Actor->GetName(), *DestLocation.ToString());
}

void AUWTeleporter::ExecuteFadeTeleport(AActor* Actor, const FTransform& Destination)
{
	if (!Actor)
	{
		return;
	}

	TeleportingActors.Add(Actor);

	// Get player controller for fade
	APlayerController* PC = nullptr;
	if (APawn* Pawn = Cast<APawn>(Actor))
	{
		PC = Cast<APlayerController>(Pawn->GetController());
	}

	if (PC && PC->PlayerCameraManager)
	{
		// Fade out
		PC->PlayerCameraManager->StartCameraFade(0.0f, 1.0f, FadeDuration, FadeColor, false, true);

		// Schedule teleport and fade in — capture as weak pointers to avoid use-after-free
		FTimerHandle TimerHandle;
		TWeakObjectPtr<AActor> WeakActor = Actor;
		TWeakObjectPtr<APlayerController> WeakPC = PC;
		GetWorld()->GetTimerManager().SetTimer(TimerHandle,
			FTimerDelegate::CreateWeakLambda(this, [this, WeakActor, Destination, WeakPC]()
			{
				AActor* TeleportActor = WeakActor.Get();
				if (!TeleportActor)
				{
					return;
				}

				ExecuteTeleport(TeleportActor, Destination);

				APlayerController* TeleportPC = WeakPC.Get();
				if (TeleportPC && TeleportPC->PlayerCameraManager)
				{
					TeleportPC->PlayerCameraManager->StartCameraFade(1.0f, 0.0f, FadeDuration, FadeColor, false, false);
				}
			}),
			FadeDuration, false);
	}
	else
	{
		// No camera manager, instant teleport
		ExecuteTeleport(Actor, Destination);
	}
}

void AUWTeleporter::ApplyCooldown(AActor* Actor)
{
	if (Actor && Cooldown > 0.0f)
	{
		CooldownMap.Add(Actor, GetWorld()->GetTimeSeconds());
	}
}

bool AUWTeleporter::PassesFilter(AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	// Players only
	if (bPlayersOnly)
	{
		if (!Actor->IsA(APawn::StaticClass()))
		{
			return false;
		}

		APawn* Pawn = Cast<APawn>(Actor);
		if (!Pawn || !Pawn->IsPlayerControlled())
		{
			return false;
		}
	}

	// Class filter
	if (AllowedClasses.Num() > 0)
	{
		bool bAllowed = false;
		for (const TSubclassOf<AActor>& AllowedClass : AllowedClasses)
		{
			if (Actor->IsA(AllowedClass))
			{
				bAllowed = true;
				break;
			}
		}
		if (!bAllowed)
		{
			return false;
		}
	}

	return true;
}

void AUWTeleporter::OnTeleportOverlapBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (bTeleportOnOverlap && !bRequireInteraction)
	{
		TeleportActor(OtherActor);
	}
}
