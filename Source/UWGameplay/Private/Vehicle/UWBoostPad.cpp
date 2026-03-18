// Copyright NALWorlds Team. All Rights Reserved.

#include "Vehicle/UWBoostPad.h"
#include "Vehicle/UWVehicleBase.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/ArrowComponent.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWBoostPad, Log, All);

AUWBoostPad::AUWBoostPad()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f; // Tick at 20Hz for cooldown cleanup and sustained boosts
	bReplicates = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	PadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PadMesh"));
	PadMesh->SetupAttachment(SceneRoot);
	PadMesh->SetCollisionProfileName(TEXT("BlockAll"));

	BoostVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("BoostVolume"));
	BoostVolume->SetupAttachment(SceneRoot);
	BoostVolume->SetBoxExtent(FVector(150.0f, 150.0f, 50.0f));
	BoostVolume->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	BoostVolume->SetGenerateOverlapEvents(true);

	ArrowDirection = CreateDefaultSubobject<UArrowComponent>(TEXT("ArrowDirection"));
	ArrowDirection->SetupAttachment(SceneRoot);
	ArrowDirection->SetRelativeLocation(FVector(0.0f, 0.0f, 30.0f));
	ArrowDirection->ArrowSize = 2.0f;
	ArrowDirection->ArrowLength = 200.0f;
	ArrowDirection->SetHiddenInGame(true);
}

void AUWBoostPad::BeginPlay()
{
	Super::BeginPlay();

	BoostVolume->OnComponentBeginOverlap.AddDynamic(this, &AUWBoostPad::OnBoostVolumeBeginOverlap);
}

void AUWBoostPad::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Clean up expired cooldowns
	CleanupExpiredCooldowns();

	// Apply sustained boost forces to tracked actors
	if (SustainedBoostActors.Num() > 0)
	{
		const FVector Direction = GetEffectiveBoostDirection();
		TArray<TWeakObjectPtr<AActor>> ToRemove;

		for (auto& Pair : SustainedBoostActors)
		{
			if (!Pair.Key.IsValid())
			{
				ToRemove.Add(Pair.Key);
				continue;
			}

			Pair.Value -= DeltaTime;
			if (Pair.Value <= 0.0f)
			{
				ToRemove.Add(Pair.Key);
				continue;
			}

			ApplySustainedForce(Pair.Key.Get(), DeltaTime);
		}

		for (const TWeakObjectPtr<AActor>& Key : ToRemove)
		{
			SustainedBoostActors.Remove(Key);
		}
	}

	// Disable tick if nothing to process
	if (SustainedBoostActors.Num() == 0 && ActorCooldowns.Num() == 0)
	{
		SetActorTickEnabled(false);
	}
}

void AUWBoostPad::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWBoostPad, bIsActive);
}

void AUWBoostPad::OnRep_IsActive()
{
	// Client-side visuals could update here
}

void AUWBoostPad::SetActive(bool bNewActive)
{
	bIsActive = bNewActive;

	if (!bIsActive)
	{
		// Clear sustained boosts when deactivated
		SustainedBoostActors.Empty();
	}

	UE_LOG(LogUWBoostPad, Verbose, TEXT("BoostPad %s: %s."),
		*GetName(), bIsActive ? TEXT("Activated") : TEXT("Deactivated"));
}

void AUWBoostPad::OnBoostVolumeBeginOverlap(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (!bIsActive || !OtherActor)
	{
		return;
	}

	// Skip self-overlap
	if (OtherActor == this)
	{
		return;
	}

	// Check cooldown
	if (IsActorOnCooldown(OtherActor))
	{
		return;
	}

	ApplyBoostToActor(OtherActor);
}

FVector AUWBoostPad::GetEffectiveBoostDirection() const
{
	if (bUseForward || BoostDirection.IsNearlyZero())
	{
		return GetActorForwardVector();
	}

	return BoostDirection.GetSafeNormal();
}

bool AUWBoostPad::IsActorOnCooldown(AActor* Actor) const
{
	if (!Actor || CooldownPerActor <= 0.0f)
	{
		return false;
	}

	const TWeakObjectPtr<AActor> WeakActor(Actor);
	if (const float* ExpiryTime = ActorCooldowns.Find(WeakActor))
	{
		if (GetWorld())
		{
			return GetWorld()->GetTimeSeconds() < *ExpiryTime;
		}
	}

	return false;
}

void AUWBoostPad::ApplyBoostToActor(AActor* Actor)
{
	if (!Actor)
	{
		return;
	}

	const FVector Direction = GetEffectiveBoostDirection();

	// Set cooldown
	if (CooldownPerActor > 0.0f && GetWorld())
	{
		const TWeakObjectPtr<AActor> WeakActor(Actor);
		ActorCooldowns.Add(WeakActor, GetWorld()->GetTimeSeconds() + CooldownPerActor);
		SetActorTickEnabled(true);
	}

	// Sustained boost: track the actor for ongoing force application
	if (BoostDuration > 0.0f)
	{
		SustainedBoostActors.Add(TWeakObjectPtr<AActor>(Actor), BoostDuration);
		SetActorTickEnabled(true);

		// Fire events
		OnActorBoosted.Broadcast(Actor, Direction);
		K2_OnActorBoosted(Actor, Direction);

		UE_LOG(LogUWBoostPad, Verbose, TEXT("BoostPad %s: Started sustained boost on %s (%.1fs)."),
			*GetName(), *Actor->GetName(), BoostDuration);
		return;
	}

	// Instant impulse
	const FVector BoostVector = Direction * BoostForce;

	// Try character first (LaunchCharacter)
	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		if (bAddToVelocity)
		{
			Character->LaunchCharacter(BoostVector, false, false);
		}
		else
		{
			Character->LaunchCharacter(BoostVector, true, true);
		}
	}
	// Try UWVehicleBase
	else if (AUWVehicleBase* Vehicle = Cast<AUWVehicleBase>(Actor))
	{
		// Add speed in the boost direction
		const float SpeedBoost = BoostForce;
		if (bAddToVelocity)
		{
			Vehicle->CurrentSpeed += SpeedBoost;
		}
		else
		{
			Vehicle->CurrentSpeed = SpeedBoost;
		}
	}
	// Try physics actor (any component with physics simulation)
	else
	{
		UPrimitiveComponent* PrimComp = Cast<UPrimitiveComponent>(Actor->GetRootComponent());
		if (PrimComp && PrimComp->IsSimulatingPhysics())
		{
			if (bAddToVelocity)
			{
				PrimComp->AddImpulse(BoostVector, NAME_None, true);
			}
			else
			{
				PrimComp->SetPhysicsLinearVelocity(BoostVector);
			}
		}
	}

	// Fire events
	OnActorBoosted.Broadcast(Actor, Direction);
	K2_OnActorBoosted(Actor, Direction);

	UE_LOG(LogUWBoostPad, Verbose, TEXT("BoostPad %s: Instant boost applied to %s (force: %.1f)."),
		*GetName(), *Actor->GetName(), BoostForce);
}

void AUWBoostPad::ApplySustainedForce(AActor* Actor, float DeltaTime)
{
	if (!Actor)
	{
		return;
	}

	const FVector Direction = GetEffectiveBoostDirection();
	const FVector ForcePerFrame = Direction * BoostForce * DeltaTime;

	// Character: add movement input
	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
		{
			MoveComp->AddForce(Direction * BoostForce);
		}
	}
	// Vehicle: continuously add speed
	else if (AUWVehicleBase* Vehicle = Cast<AUWVehicleBase>(Actor))
	{
		Vehicle->CurrentSpeed += BoostForce * DeltaTime;
	}
	// Physics: add force
	else
	{
		UPrimitiveComponent* PrimComp = Cast<UPrimitiveComponent>(Actor->GetRootComponent());
		if (PrimComp && PrimComp->IsSimulatingPhysics())
		{
			PrimComp->AddForce(Direction * BoostForce);
		}
	}
}

void AUWBoostPad::CleanupExpiredCooldowns()
{
	if (ActorCooldowns.Num() == 0 || !GetWorld())
	{
		return;
	}

	const float CurrentTime = GetWorld()->GetTimeSeconds();
	TArray<TWeakObjectPtr<AActor>> ToRemove;

	for (const auto& Pair : ActorCooldowns)
	{
		if (!Pair.Key.IsValid() || CurrentTime >= Pair.Value)
		{
			ToRemove.Add(Pair.Key);
		}
	}

	for (const TWeakObjectPtr<AActor>& Key : ToRemove)
	{
		ActorCooldowns.Remove(Key);
	}
}
