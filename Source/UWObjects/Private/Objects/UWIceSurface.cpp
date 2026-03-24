// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWIceSurface.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWIceSurface::AUWIceSurface()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	IceMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("IceMesh"));
	RootComponent = IceMesh;
	IceMesh->SetCollisionProfileName(TEXT("BlockAll"));

	SurfaceOverlap = CreateDefaultSubobject<UBoxComponent>(TEXT("SurfaceOverlap"));
	SurfaceOverlap->SetupAttachment(RootComponent);
	SurfaceOverlap->SetBoxExtent(FVector(200.0f, 200.0f, 30.0f));
	SurfaceOverlap->SetRelativeLocation(FVector(0.0f, 0.0f, 30.0f));
	SurfaceOverlap->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	SurfaceOverlap->SetGenerateOverlapEvents(true);
}

void AUWIceSurface::BeginPlay()
{
	Super::BeginPlay();

	CurrentHealth = BreakHealth;

	SurfaceOverlap->OnComponentBeginOverlap.AddDynamic(this, &AUWIceSurface::OnSurfaceOverlapBegin);
	SurfaceOverlap->OnComponentEndOverlap.AddDynamic(this, &AUWIceSurface::OnSurfaceOverlapEnd);
}

void AUWIceSurface::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWIceSurface, CurrentHealth);
	DOREPLIFETIME(AUWIceSurface, bIsBroken);
}

void AUWIceSurface::OnRep_CurrentHealth()
{
	if (CurrentHealth <= 0.0f && !bIsBroken)
	{
		bIsBroken = true;
		IceMesh->SetVisibility(false);
		IceMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void AUWIceSurface::OnSurfaceOverlapBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || bIsBroken)
	{
		return;
	}

	ApplyIceFriction(OtherActor);

	OnActorOnIce.Broadcast(this, OtherActor);
	K2_OnActorOnIce(OtherActor);

	UE_LOG(LogUWObjects, Verbose, TEXT("IceSurface %s: %s stepped on ice"), *GetName(), *OtherActor->GetName());
}

void AUWIceSurface::OnSurfaceOverlapEnd(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!OtherActor)
	{
		return;
	}

	RestoreFriction(OtherActor);

	UE_LOG(LogUWObjects, Verbose, TEXT("IceSurface %s: %s left ice"), *GetName(), *OtherActor->GetName());
}

void AUWIceSurface::ApplyIceFriction(AActor* Actor)
{
	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			// Store original friction
			OriginalFriction.Add(Actor, Movement->GroundFriction);

			// Apply ice friction
			Movement->GroundFriction = Friction;
			Movement->BrakingDecelerationWalking = Movement->BrakingDecelerationWalking * Friction;
		}
	}
}

void AUWIceSurface::RestoreFriction(AActor* Actor)
{
	float OriginalValue = 8.0f; // UE default
	if (float* Stored = OriginalFriction.Find(Actor))
	{
		OriginalValue = *Stored;
		OriginalFriction.Remove(Actor);
	}

	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			Movement->GroundFriction = OriginalValue;
			Movement->BrakingDecelerationWalking = Movement->GetClass()->GetDefaultObject<UCharacterMovementComponent>()->BrakingDecelerationWalking;
		}
	}
}

float AUWIceSurface::ApplyDamage_Implementation(const FUWDamageContext& Context)
{
	if (!HasAuthority() || !bBreakable || bIsBroken || !IsActive())
	{
		return 0.0f;
	}

	const float Resistance = GetResistance(Context.DamageType);
	const float FinalDamage = FMath::Max(Context.BaseDamage * (1.0f - Resistance), 0.0f);

	CurrentHealth = FMath::Max(CurrentHealth - FinalDamage, 0.0f);

	UE_LOG(LogUWObjects, Verbose, TEXT("IceSurface %s: Took %.1f damage (%.1f remaining)"),
		*GetName(), FinalDamage, CurrentHealth);

	if (CurrentHealth <= 0.0f)
	{
		BreakIce(Context);
	}

	return FinalDamage;
}

float AUWIceSurface::GetResistance_Implementation(FGameplayTag DamageType) const
{
	return 0.0f;
}

void AUWIceSurface::BreakIce(const FUWDamageContext& FinalHit)
{
	if (bIsBroken)
	{
		return;
	}

	bIsBroken = true;
	CurrentHealth = 0.0f;

	// Hide mesh and disable collision
	IceMesh->SetVisibility(false);
	IceMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SurfaceOverlap->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Restore friction for all actors currently on the ice
	TArray<TWeakObjectPtr<AActor>> ActorsToRestore;
	OriginalFriction.GetKeys(ActorsToRestore);
	for (const auto& WeakActor : ActorsToRestore)
	{
		if (AActor* Actor = WeakActor.Get())
		{
			RestoreFriction(Actor);
		}
	}
	OriginalFriction.Empty();

	OnIceBroken.Broadcast(this);
	K2_OnIceBroken();

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Broken"));
	Payload.bBoolValue = true;
	Payload.RelatedActor = FinalHit.Instigator.Get();
	Payload.Location = FinalHit.HitLocation;
	SendSignal(FName(TEXT("Broken")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("IceSurface %s: Broken"), *GetName());
}

void AUWIceSurface::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Break")))
	{
		if (HasAuthority() && bBreakable && !bIsBroken)
		{
			FUWDamageContext Context;
			Context.Instigator = Sender;
			Context.BaseDamage = BreakHealth;
			BreakIce(Context);
		}
	}
}

void AUWIceSurface::Reset()
{
	Super::Reset();

	// Restore friction for all tracked actors
	TArray<TWeakObjectPtr<AActor>> ActorsToRestore;
	OriginalFriction.GetKeys(ActorsToRestore);
	for (const auto& WeakActor : ActorsToRestore)
	{
		if (AActor* Actor = WeakActor.Get())
		{
			RestoreFriction(Actor);
		}
	}
	OriginalFriction.Empty();

	bIsBroken = false;
	CurrentHealth = BreakHealth;

	IceMesh->SetVisibility(true);
	IceMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	SurfaceOverlap->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
}
