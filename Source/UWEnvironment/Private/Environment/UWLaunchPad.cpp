// Copyright NALWorlds Team. All Rights Reserved.

#include "Environment/UWLaunchPad.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "UEWorldsGameplay.h"

AUWLaunchPad::AUWLaunchPad()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 5.0f; // Infrequent tick for cooldown cleanup only

	PadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PadMesh"));
	RootComponent = PadMesh;
	PadMesh->SetMobility(EComponentMobility::Static);
	PadMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));

	TriggerBox = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerBox"));
	TriggerBox->SetupAttachment(RootComponent);
	TriggerBox->SetBoxExtent(FVector(100.0f, 100.0f, 50.0f));
	TriggerBox->SetRelativeLocation(FVector(0.0f, 0.0f, 60.0f));
	TriggerBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	TriggerBox->SetGenerateOverlapEvents(true);
}

void AUWLaunchPad::BeginPlay()
{
	Super::BeginPlay();

	TriggerBox->OnComponentBeginOverlap.AddDynamic(this, &AUWLaunchPad::HandleBeginOverlap);
}

void AUWLaunchPad::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Periodically clean up expired cooldown entries
	CleanupCooldowns();
}

void AUWLaunchPad::HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || !HasAuthority() || !IsActive())
	{
		return;
	}

	if (OtherActor == this)
	{
		return;
	}

	TryLaunchActor(OtherActor);
}

bool AUWLaunchPad::TryLaunchActor(AActor* TargetActor)
{
	if (!TargetActor)
	{
		return false;
	}

	// Check cooldown
	TWeakObjectPtr<AActor> WeakActor = TargetActor;
	const float CurrentTime = GetWorld()->GetTimeSeconds();

	if (const float* LastTime = LastLaunchTime.Find(WeakActor))
	{
		if (CurrentTime - *LastTime < LaunchCooldown)
		{
			return false;
		}
	}

	// Record launch time
	LastLaunchTime.FindOrAdd(WeakActor) = CurrentTime;

	// Try to launch as character first
	ACharacter* Character = Cast<ACharacter>(TargetActor);
	if (Character && Character->GetCharacterMovement())
	{
		FVector FinalVelocity;
		if (bOverrideXY)
		{
			// Override entire velocity
			FinalVelocity = LaunchVelocity;
		}
		else
		{
			// Keep current XY velocity, apply Z
			FinalVelocity = Character->GetVelocity();
			FinalVelocity.Z = LaunchVelocity.Z;
		}

		Character->LaunchCharacter(FinalVelocity, bOverrideXY, true);

		UE_LOG(LogUWEnvironment, Verbose, TEXT("LaunchPad %s: Launched character %s with velocity %s"),
			*GetName(), *Character->GetName(), *FinalVelocity.ToString());
	}
	else
	{
		// Try physics body impulse
		UPrimitiveComponent* PrimComp = Cast<UPrimitiveComponent>(TargetActor->GetRootComponent());
		if (PrimComp && PrimComp->IsSimulatingPhysics())
		{
			PrimComp->AddImpulse(LaunchVelocity, NAME_None, true);

			UE_LOG(LogUWEnvironment, Verbose, TEXT("LaunchPad %s: Applied impulse to %s"),
				*GetName(), *TargetActor->GetName());
		}
		else
		{
			// Non-character, non-physics actor - cannot launch
			return false;
		}
	}

	// Fire events
	OnLaunched.Broadcast(this, TargetActor);
	K2_OnLaunched(TargetActor);

	// Send signal to connected primitives
	FUWSignalPayload LaunchPayload;
	LaunchPayload.SignalName = FName(TEXT("Launched"));
	LaunchPayload.RelatedActor = TargetActor;
	LaunchPayload.Location = TargetActor->GetActorLocation();
	LaunchPayload.Value = LaunchVelocity.Size();
	SendSignal(FName(TEXT("Launched")), LaunchPayload);

	return true;
}

void AUWLaunchPad::CleanupCooldowns()
{
	const float CurrentTime = GetWorld()->GetTimeSeconds();
	const float ExpireThreshold = LaunchCooldown * 2.0f; // Keep entries for 2x cooldown

	TArray<TWeakObjectPtr<AActor>> ToRemove;
	for (auto& Pair : LastLaunchTime)
	{
		if (!Pair.Key.IsValid() || (CurrentTime - Pair.Value) > ExpireThreshold)
		{
			ToRemove.Add(Pair.Key);
		}
	}

	for (const auto& Key : ToRemove)
	{
		LastLaunchTime.Remove(Key);
	}
}
