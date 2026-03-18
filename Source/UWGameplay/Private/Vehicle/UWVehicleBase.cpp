// Copyright NALWorlds Team. All Rights Reserved.

#include "Vehicle/UWVehicleBase.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Character.h"
#include "Net/UnrealNetwork.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWVehicle, Log, All);

AUWVehicleBase::AUWVehicleBase()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	VehicleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VehicleMesh"));
	VehicleMesh->SetupAttachment(SceneRoot);
	VehicleMesh->SetCollisionProfileName(TEXT("BlockAll"));

	VehicleCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("VehicleCollision"));
	VehicleCollision->SetupAttachment(SceneRoot);
	VehicleCollision->SetBoxExtent(FVector(200.0f, 100.0f, 75.0f));
	VehicleCollision->SetCollisionProfileName(TEXT("Pawn"));
	VehicleCollision->SetSimulatePhysics(false);

	MovementComponent = CreateDefaultSubobject<UFloatingPawnMovement>(TEXT("MovementComponent"));
	MovementComponent->MaxSpeed = MaxSpeed;
	MovementComponent->Acceleration = Acceleration;
	MovementComponent->Deceleration = Deceleration;

	DriverSeat = CreateDefaultSubobject<USceneComponent>(TEXT("DriverSeat"));
	DriverSeat->SetupAttachment(SceneRoot);
	DriverSeat->SetRelativeLocation(FVector(0.0f, 0.0f, 80.0f));

	ExitPoint = CreateDefaultSubobject<USceneComponent>(TEXT("ExitPoint"));
	ExitPoint->SetupAttachment(SceneRoot);
	ExitPoint->SetRelativeLocation(FVector(0.0f, 200.0f, 50.0f));

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(SceneRoot);
	SpringArm->TargetArmLength = 600.0f;
	SpringArm->SetRelativeRotation(FRotator(-15.0f, 0.0f, 0.0f));
	SpringArm->bUsePawnControlRotation = true;
	SpringArm->bEnableCameraLag = true;
	SpringArm->CameraLagSpeed = 5.0f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm);
}

void AUWVehicleBase::BeginPlay()
{
	Super::BeginPlay();

	// Sync movement component settings with our properties
	MovementComponent->MaxSpeed = MaxSpeed;
	MovementComponent->Acceleration = Acceleration;
	MovementComponent->Deceleration = Deceleration;

	HealthCurrent = HealthMax;
}

void AUWVehicleBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bIsDestroyed)
	{
		return;
	}

	if (bIsOccupied)
	{
		UpdateMovement(DeltaTime);
	}
	else
	{
		// Decelerate to stop when nobody is driving
		CurrentSpeed = FMath::FInterpTo(CurrentSpeed, 0.0f, DeltaTime, Deceleration / MaxSpeed);
		if (FMath::Abs(CurrentSpeed) < 1.0f)
		{
			CurrentSpeed = 0.0f;
		}
	}
}

void AUWVehicleBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWVehicleBase, CurrentSpeed);
	DOREPLIFETIME(AUWVehicleBase, bIsOccupied);
	DOREPLIFETIME(AUWVehicleBase, CurrentDriver);
	DOREPLIFETIME(AUWVehicleBase, HealthCurrent);
}

void AUWVehicleBase::OnRep_IsOccupied()
{
	// Client-side visuals could update here (e.g., show/hide driver)
}

bool AUWVehicleBase::TryEnterVehicle(APawn* Driver)
{
	if (!Driver)
	{
		return false;
	}

	if (bIsOccupied)
	{
		UE_LOG(LogUWVehicle, Warning, TEXT("Vehicle %s: Already occupied."), *GetName());
		return false;
	}

	if (bIsDestroyed)
	{
		UE_LOG(LogUWVehicle, Warning, TEXT("Vehicle %s: Destroyed, cannot enter."), *GetName());
		return false;
	}

	// Store reference to the driver
	CurrentDriver = Driver;
	bIsOccupied = true;

	// Hide the driver pawn
	Driver->SetActorHiddenInGame(true);
	Driver->SetActorEnableCollision(false);

	// Attach driver to the seat
	Driver->AttachToComponent(DriverSeat, FAttachmentTransformRules::SnapToTargetNotIncludingScale);

	// Transfer control: make the player possess the vehicle
	if (AController* DriverController = Driver->GetController())
	{
		DriverController->Possess(this);
	}

	// Fire events
	OnVehicleEntered.Broadcast(Driver);
	K2_OnVehicleEntered(Driver);

	UE_LOG(LogUWVehicle, Log, TEXT("Vehicle %s: %s entered."), *GetName(), *Driver->GetName());

	return true;
}

bool AUWVehicleBase::ExitVehicle()
{
	if (!bIsOccupied || !CurrentDriver.IsValid())
	{
		return false;
	}

	APawn* Driver = CurrentDriver.Get();

	// Detach driver from vehicle
	Driver->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

	// Move driver to exit point
	if (ExitPoint)
	{
		Driver->SetActorLocation(ExitPoint->GetComponentLocation());
		Driver->SetActorRotation(ExitPoint->GetComponentRotation());
	}

	// Show the driver pawn again
	Driver->SetActorHiddenInGame(false);
	Driver->SetActorEnableCollision(true);

	// Return control to the driver pawn
	if (AController* VehicleController = GetController())
	{
		VehicleController->Possess(Driver);
	}

	// Clear state
	APawn* PreviousDriver = Driver;
	CurrentDriver = nullptr;
	bIsOccupied = false;
	ThrottleInput = 0.0f;
	SteeringInput = 0.0f;

	// Fire events
	OnVehicleExited.Broadcast(PreviousDriver);
	K2_OnVehicleExited(PreviousDriver);

	UE_LOG(LogUWVehicle, Log, TEXT("Vehicle %s: %s exited."), *GetName(), *PreviousDriver->GetName());

	return true;
}

void AUWVehicleBase::Accelerate(float InputValue)
{
	ThrottleInput = FMath::Clamp(InputValue, -1.0f, 1.0f);
}

void AUWVehicleBase::Steer(float InputValue)
{
	SteeringInput = FMath::Clamp(InputValue, -1.0f, 1.0f);
}

bool AUWVehicleBase::ActivateBoost()
{
	if (!bHasBoost || bBoostActive || bBoostOnCooldown || bIsDestroyed)
	{
		return false;
	}

	bBoostActive = true;

	// Set timer to end boost
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(
			BoostDurationHandle,
			this,
			&AUWVehicleBase::EndBoost,
			BoostDuration,
			false
		);
	}

	OnBoostActivated.Broadcast();
	K2_OnBoostActivated();

	UE_LOG(LogUWVehicle, Verbose, TEXT("Vehicle %s: Boost activated (%.1fs)."), *GetName(), BoostDuration);

	return true;
}

float AUWVehicleBase::ApplyDamage(float Damage, AActor* DamageInstigator)
{
	if (bIsDestroyed || Damage <= 0.0f)
	{
		return HealthCurrent;
	}

	HealthCurrent = FMath::Max(0.0f, HealthCurrent - Damage);

	UE_LOG(LogUWVehicle, Log, TEXT("Vehicle %s: Took %.1f damage from %s (HP: %.1f/%.1f)."),
		*GetName(), Damage,
		DamageInstigator ? *DamageInstigator->GetName() : TEXT("NULL"),
		HealthCurrent, HealthMax);

	if (HealthCurrent <= 0.0f)
	{
		HandleDestruction();
	}

	return HealthCurrent;
}

float AUWVehicleBase::GetSpeedPercent() const
{
	if (MaxSpeed <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Clamp(FMath::Abs(CurrentSpeed) / MaxSpeed, 0.0f, 1.0f);
}

APawn* AUWVehicleBase::GetDriver() const
{
	return CurrentDriver.Get();
}

void AUWVehicleBase::UpdateMovement(float DeltaTime)
{
	// Calculate effective max speed
	float EffectiveMaxSpeed = MaxSpeed;
	if (bBoostActive)
	{
		EffectiveMaxSpeed *= BoostMultiplier;
	}

	// Apply acceleration/deceleration
	if (FMath::Abs(ThrottleInput) > KINDA_SMALL_NUMBER)
	{
		CurrentSpeed += ThrottleInput * Acceleration * DeltaTime;
	}
	else
	{
		// Natural deceleration when no input
		if (CurrentSpeed > 0.0f)
		{
			CurrentSpeed = FMath::Max(0.0f, CurrentSpeed - Deceleration * DeltaTime);
		}
		else if (CurrentSpeed < 0.0f)
		{
			CurrentSpeed = FMath::Min(0.0f, CurrentSpeed + Deceleration * DeltaTime);
		}
	}

	// Clamp speed
	CurrentSpeed = FMath::Clamp(CurrentSpeed, -EffectiveMaxSpeed * 0.5f, EffectiveMaxSpeed);

	// Apply steering rotation (only when moving)
	if (FMath::Abs(CurrentSpeed) > 10.0f && FMath::Abs(SteeringInput) > KINDA_SMALL_NUMBER)
	{
		// Steering is proportional to speed (more realistic feel)
		const float SpeedFactor = FMath::Clamp(FMath::Abs(CurrentSpeed) / (MaxSpeed * 0.5f), 0.2f, 1.0f);
		const float YawDelta = SteeringInput * TurnRate * SpeedFactor * DeltaTime;

		// Reverse steering direction when going backwards
		const float SteerSign = (CurrentSpeed >= 0.0f) ? 1.0f : -1.0f;

		FRotator CurrentRot = GetActorRotation();
		CurrentRot.Yaw += YawDelta * SteerSign;
		SetActorRotation(CurrentRot);
	}

	// Apply movement in forward direction
	if (FMath::Abs(CurrentSpeed) > KINDA_SMALL_NUMBER)
	{
		const FVector ForwardVector = GetActorForwardVector();
		const FVector Movement = ForwardVector * CurrentSpeed * DeltaTime;
		AddActorWorldOffset(Movement, true);
	}

	// Sync to movement component for other systems that query it
	MovementComponent->MaxSpeed = EffectiveMaxSpeed;
}

void AUWVehicleBase::EndBoost()
{
	bBoostActive = false;
	bBoostOnCooldown = true;

	// Set cooldown timer
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(
			BoostCooldownHandle,
			this,
			&AUWVehicleBase::ResetBoostCooldown,
			BoostCooldown,
			false
		);
	}

	OnBoostEnded.Broadcast();
	K2_OnBoostEnded();

	UE_LOG(LogUWVehicle, Verbose, TEXT("Vehicle %s: Boost ended, cooldown %.1fs."), *GetName(), BoostCooldown);
}

void AUWVehicleBase::ResetBoostCooldown()
{
	bBoostOnCooldown = false;

	UE_LOG(LogUWVehicle, Verbose, TEXT("Vehicle %s: Boost cooldown reset."), *GetName());
}

void AUWVehicleBase::HandleDestruction()
{
	if (bIsDestroyed)
	{
		return;
	}

	bIsDestroyed = true;

	// Eject driver if occupied
	if (bIsOccupied)
	{
		ExitVehicle();
	}

	// Clear boost timers
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(BoostDurationHandle);
		GetWorld()->GetTimerManager().ClearTimer(BoostCooldownHandle);
	}

	bBoostActive = false;
	bBoostOnCooldown = false;
	CurrentSpeed = 0.0f;

	OnVehicleDestroyed.Broadcast();
	K2_OnVehicleDestroyed();

	UE_LOG(LogUWVehicle, Log, TEXT("Vehicle %s: Destroyed."), *GetName());
}
