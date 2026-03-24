// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWClimbableSurface.h"
#include "Components/BoxComponent.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWClimbableSurface::AUWClimbableSurface()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;

	SurfaceMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SurfaceMesh"));
	RootComponent = SurfaceMesh;
	SurfaceMesh->SetCollisionProfileName(TEXT("BlockAll"));

	ClimbZone = CreateDefaultSubobject<UBoxComponent>(TEXT("ClimbZone"));
	ClimbZone->SetupAttachment(SurfaceMesh);
	ClimbZone->SetBoxExtent(FVector(50.0f, 200.0f, 300.0f));
	ClimbZone->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	ClimbZone->SetGenerateOverlapEvents(true);

	ClimbPath = CreateDefaultSubobject<USplineComponent>(TEXT("ClimbPath"));
	ClimbPath->SetupAttachment(SurfaceMesh);
}

void AUWClimbableSurface::BeginPlay()
{
	Super::BeginPlay();

	ClimbZone->OnComponentBeginOverlap.AddDynamic(this, &AUWClimbableSurface::OnClimbZoneBeginOverlap);
	ClimbZone->OnComponentEndOverlap.AddDynamic(this, &AUWClimbableSurface::OnClimbZoneEndOverlap);
}

void AUWClimbableSurface::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (HasAuthority() && ClimberStates.Num() > 0)
	{
		UpdateClimbers(DeltaTime);
	}
}

void AUWClimbableSurface::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWClimbableSurface, ActiveClimbers);
}

bool AUWClimbableSurface::IsClimbing(AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	for (const FClimberState& State : ClimberStates)
	{
		if (State.Actor == Actor)
		{
			return true;
		}
	}
	return false;
}

bool AUWClimbableSurface::StartClimbing(AActor* Climber)
{
	if (!Climber || !HasAuthority())
	{
		return false;
	}

	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	// Already climbing?
	if (IsClimbing(Climber))
	{
		return false;
	}

	ACharacter* Character = Cast<ACharacter>(Climber);
	if (!Character)
	{
		return false;
	}

	UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement();
	if (!MoveComp)
	{
		return false;
	}

	// Enter flying mode to allow free climbing movement
	MoveComp->SetMovementMode(MOVE_Flying);
	MoveComp->StopMovementImmediately();

	FClimberState NewState;
	NewState.Actor = Climber;
	NewState.SplineProgress = 0.0f;
	ClimberStates.Add(NewState);

	ActiveClimbers.Add(Climber);
	PrimaryActorTick.SetTickFunctionEnable(true);

	OnClimberAttached.Broadcast(this, Climber);
	K2_OnClimberAttached(Climber);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("ClimberAttached"));
	Payload.bBoolValue = true;
	Payload.RelatedActor = Climber;
	SendSignal(FName(TEXT("ClimberAttached")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("ClimbableSurface %s: %s started climbing"),
		*GetName(), *Climber->GetName());

	return true;
}

void AUWClimbableSurface::StopClimbing(AActor* Climber, bool bJumpOff)
{
	if (!Climber)
	{
		return;
	}

	int32 FoundIndex = INDEX_NONE;
	for (int32 i = 0; i < ClimberStates.Num(); ++i)
	{
		if (ClimberStates[i].Actor == Climber)
		{
			FoundIndex = i;
			break;
		}
	}

	if (FoundIndex == INDEX_NONE)
	{
		return;
	}

	ClimberStates.RemoveAt(FoundIndex);
	ActiveClimbers.Remove(Climber);

	ACharacter* Character = Cast<ACharacter>(Climber);
	if (Character)
	{
		if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
		{
			MoveComp->SetMovementMode(MOVE_Falling);

			if (bJumpOff && bCanJumpOff)
			{
				// Get the surface normal and apply jump force
				const FVector SurfaceNormal = SurfaceMesh->GetForwardVector();
				const FVector WorldJumpForce = SurfaceNormal * JumpOffForce.X +
					FVector::UpVector * JumpOffForce.Z +
					Character->GetActorRightVector() * JumpOffForce.Y;
				Character->LaunchCharacter(WorldJumpForce, true, true);
			}
		}
	}

	if (ClimberStates.Num() == 0)
	{
		PrimaryActorTick.SetTickFunctionEnable(false);
	}

	OnClimberDetached.Broadcast(this, Climber);
	K2_OnClimberDetached(Climber);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("ClimberDetached"));
	Payload.bBoolValue = false;
	Payload.RelatedActor = Climber;
	SendSignal(FName(TEXT("ClimberDetached")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("ClimbableSurface %s: %s stopped climbing (jump: %s)"),
		*GetName(), *Climber->GetName(), bJumpOff ? TEXT("yes") : TEXT("no"));
}

void AUWClimbableSurface::UpdateClimbers(float DeltaTime)
{
	const float SplineLength = ClimbPath ? ClimbPath->GetSplineLength() : 0.0f;
	const bool bUseSpline = (SplineLength > 0.0f);

	for (int32 i = ClimberStates.Num() - 1; i >= 0; --i)
	{
		FClimberState& State = ClimberStates[i];
		AActor* Climber = State.Actor.Get();

		if (!IsValid(Climber))
		{
			ClimberStates.RemoveAt(i);
			continue;
		}

		ACharacter* Character = Cast<ACharacter>(Climber);
		if (!Character)
		{
			continue;
		}

		// Drain stamina
		if (bRequiresStamina)
		{
			DrainClimberStamina(Climber, DeltaTime);
		}

		// Get input from the character's movement component
		UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement();
		if (!MoveComp)
		{
			continue;
		}

		const FVector InputVector = MoveComp->GetLastInputVector();

		if (bUseSpline)
		{
			// Move along spline based on vertical input
			const float InputMagnitude = InputVector.Z + InputVector.X; // Up input or forward input
			State.SplineProgress += InputMagnitude * ClimbSpeed * DeltaTime;
			State.SplineProgress = FMath::Clamp(State.SplineProgress, 0.0f, SplineLength);

			const FVector SplinePos = ClimbPath->GetLocationAtDistanceAlongSpline(State.SplineProgress, ESplineCoordinateSpace::World);
			Climber->SetActorLocation(SplinePos);

			// Check if reached top
			if (HasReachedTop(State))
			{
				// Move character slightly above the top point so they can stand
				const FVector TopOffset = FVector(0.0f, 0.0f, 100.0f);
				Climber->SetActorLocation(SplinePos + TopOffset);
				StopClimbing(Climber, false);
			}
		}
		else
		{
			// Free-form climb: move up/down and sideways along the surface
			const FVector UpDir = FVector::UpVector;
			const FVector RightDir = FVector::CrossProduct(SurfaceMesh->GetForwardVector(), UpDir).GetSafeNormal();

			FVector ClimbMovement = FVector::ZeroVector;
			ClimbMovement += UpDir * InputVector.Z * ClimbSpeed * DeltaTime; // Vertical (up/down)
			ClimbMovement += UpDir * InputVector.X * ClimbSpeed * DeltaTime; // Forward = climb up
			ClimbMovement += RightDir * InputVector.Y * ClimbSpeed * DeltaTime; // Strafe

			if (!ClimbMovement.IsNearlyZero())
			{
				Climber->SetActorLocation(Climber->GetActorLocation() + ClimbMovement);
				State.SplineProgress += ClimbMovement.Z; // Track vertical progress
			}
		}
	}
}

void AUWClimbableSurface::DrainClimberStamina(AActor* Climber, float DeltaTime)
{
	if (!Climber || StaminaDrainRate <= 0.0f)
	{
		return;
	}

	// Use ModifyMetric through reflection (avoids hard dependency on UWCharacter)
	static const FName StaminaMetric(TEXT("Stamina"));
	UFunction* ModifyMetricFunc = Climber->FindFunction(FName(TEXT("ModifyMetric")));
	if (ModifyMetricFunc)
	{
		struct
		{
			FName MetricName;
			float Delta;
			AActor* Causer;
			bool bIsDamage;
		} Params;
		Params.MetricName = StaminaMetric;
		Params.Delta = -StaminaDrainRate * DeltaTime;
		Params.Causer = this;
		Params.bIsDamage = false;
		Climber->ProcessEvent(ModifyMetricFunc, &Params);
	}
}

bool AUWClimbableSurface::HasReachedTop(const FClimberState& State) const
{
	if (ClimbPath && ClimbPath->GetSplineLength() > 0.0f)
	{
		return State.SplineProgress >= ClimbPath->GetSplineLength() - 10.0f;
	}

	// For free-form, check if the climber is above the surface top
	const FVector SurfaceTop = SurfaceMesh->GetComponentLocation() + FVector(0.0f, 0.0f, ClimbZone->GetScaledBoxExtent().Z);
	const AActor* Climber = State.Actor.Get();
	return Climber && Climber->GetActorLocation().Z >= SurfaceTop.Z;
}

void AUWClimbableSurface::OnClimbZoneBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	// Auto-start climbing when a character enters the zone
	if (!OtherActor || !HasAuthority())
	{
		return;
	}

	if (Cast<ACharacter>(OtherActor))
	{
		StartClimbing(OtherActor);
	}
}

void AUWClimbableSurface::OnClimbZoneEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!OtherActor)
	{
		return;
	}

	if (IsClimbing(OtherActor))
	{
		StopClimbing(OtherActor, false);
	}
}

void AUWClimbableSurface::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Activate")))
	{
		Activate();
	}
	else if (SignalName == FName(TEXT("Deactivate")))
	{
		Deactivate();
	}
}

void AUWClimbableSurface::Reset()
{
	Super::Reset();

	for (int32 i = ClimberStates.Num() - 1; i >= 0; --i)
	{
		if (AActor* Climber = ClimberStates[i].Actor.Get())
		{
			StopClimbing(Climber, false);
		}
	}
	ClimberStates.Empty();
	ActiveClimbers.Empty();
}
