// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWBouncePad.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "Curves/CurveFloat.h"
#include "UWObjects.h"

AUWBouncePad::AUWBouncePad()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	NetworkOptimizationComponent = CreateDefaultSubobject<UUWNetworkOptimizationComponent>(TEXT("NetworkOptimization"));
	NetworkOptimizationComponent->NetworkPreset = EUWNetworkPreset::LowFrequency;

	PadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PadMesh"));
	PadMesh->SetupAttachment(Root);
	PadMesh->SetCollisionProfileName(TEXT("BlockAll"));

	LaunchCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("LaunchCollision"));
	LaunchCollision->SetupAttachment(Root);
	LaunchCollision->SetBoxExtent(FVector(75.0f, 75.0f, 20.0f));
	LaunchCollision->SetRelativeLocation(FVector(0.0f, 0.0f, 25.0f));
	LaunchCollision->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	LaunchCollision->SetGenerateOverlapEvents(true);
}

void AUWBouncePad::BeginPlay()
{
	Super::BeginPlay();

	if (LaunchCollision)
	{
		LaunchCollision->OnComponentBeginOverlap.AddDynamic(this, &AUWBouncePad::OnOverlapBegin);
	}
}

void AUWBouncePad::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWBouncePad, bIsOnCooldown);
}

void AUWBouncePad::OnRep_IsOnCooldown()
{
	// Client-side visual feedback could be driven from here
}

void AUWBouncePad::OnOverlapBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == this)
	{
		return;
	}

	if (IsDisabled() || !IsActive())
	{
		return;
	}

	TryLaunchActor(OtherActor);
}

void AUWBouncePad::TryLaunchActor(AActor* Actor)
{
	if (!Actor || !GetWorld())
	{
		return;
	}

	// Cooldown check
	const float CurrentTime = GetWorld()->GetTimeSeconds();
	if ((CurrentTime - LastLaunchTime) < CooldownTime)
	{
		return;
	}

	// Character filter
	if (bOnlyAffectCharacters && !Cast<ACharacter>(Actor))
	{
		return;
	}

	// Must be a pawn for LaunchCharacter, or at least a movable actor
	ACharacter* Character = Cast<ACharacter>(Actor);

	if (Character)
	{
		// Calculate launch velocity, optionally scaled by curve
		FVector FinalLaunchVelocity = LaunchVelocity;

		if (LaunchCurve)
		{
			// Use curve to scale velocity. Evaluate at time 0 for the initial launch impulse.
			const float CurveValue = LaunchCurve->GetFloatValue(0.0f);
			FinalLaunchVelocity *= CurveValue;
		}

		const bool bXYOverride = bOverrideVelocity;
		const bool bZOverride = bOverrideVelocity;
		Character->LaunchCharacter(FinalLaunchVelocity, bXYOverride, bZOverride);
	}
	else
	{
		// For non-character pawns or actors, try to set their velocity directly
		APawn* Pawn = Cast<APawn>(Actor);
		if (Pawn)
		{
			UPrimitiveComponent* PrimComp = Cast<UPrimitiveComponent>(Pawn->GetRootComponent());
			if (PrimComp && PrimComp->IsSimulatingPhysics())
			{
				if (bOverrideVelocity)
				{
					PrimComp->SetPhysicsLinearVelocity(LaunchVelocity);
				}
				else
				{
					PrimComp->AddImpulse(LaunchVelocity, NAME_None, true);
				}
			}
		}
		else
		{
			// Not a pawn — try physics on root component
			UPrimitiveComponent* PrimComp = Cast<UPrimitiveComponent>(Actor->GetRootComponent());
			if (PrimComp && PrimComp->IsSimulatingPhysics())
			{
				if (bOverrideVelocity)
				{
					PrimComp->SetPhysicsLinearVelocity(LaunchVelocity);
				}
				else
				{
					PrimComp->AddImpulse(LaunchVelocity, NAME_None, true);
				}
			}
			else
			{
				// Cannot launch this actor type
				return;
			}
		}
	}

	// Set cooldown
	LastLaunchTime = CurrentTime;
	bIsOnCooldown = true;

	GetWorld()->GetTimerManager().SetTimer(
		CooldownTimerHandle,
		this,
		&AUWBouncePad::ResetCooldown,
		CooldownTime,
		false
	);

	// Fire events
	OnActorLaunched.Broadcast(this, Actor);
	K2_OnActorLaunched(Actor);
	K2_PlayLaunchEffect();

	// Send signal to connected primitives
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Launched"));
	Payload.bBoolValue = true;
	Payload.RelatedActor = Actor;
	Payload.Location = Actor->GetActorLocation();
	SendSignal(FName(TEXT("Launched")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("BouncePad %s: Launched %s with velocity %s"),
		*GetName(), *Actor->GetName(), *LaunchVelocity.ToString());
}

void AUWBouncePad::ResetCooldown()
{
	bIsOnCooldown = false;
}

void AUWBouncePad::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("SetLaunchVelocity")))
	{
		LaunchVelocity = Payload.Location;
	}
	else if (SignalName == FName(TEXT("SetActive")))
	{
		if (Payload.bBoolValue)
		{
			Activate();
		}
		else
		{
			Deactivate();
		}
	}
}

void AUWBouncePad::Reset()
{
	Super::Reset();

	bIsOnCooldown = false;
	LastLaunchTime = -100.0f;

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(CooldownTimerHandle);
	}
}
