// Copyright NALWorlds Team. All Rights Reserved.

#include "Flight/UWFlightPawnBase.h"
#include "Flight/UWFlightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"

AUWFlightPawnBase::AUWFlightPawnBase()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicateMovement(true);

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	SetRootComponent(BodyMesh);
	BodyMesh->SetSimulatePhysics(true);
	BodyMesh->SetEnableGravity(true);
	BodyMesh->SetLinearDamping(0.05f);
	BodyMesh->SetAngularDamping(2.0f);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	BodyMesh->BodyInstance.bUseCCD = true;

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(BodyMesh);
	SpringArm->TargetArmLength = 600.0f;
	SpringArm->SocketOffset = FVector(0.0f, 0.0f, 100.0f);
	SpringArm->bDoCollisionTest = false;     // craft don't want camera occlusion glitches
	SpringArm->bEnableCameraLag = true;
	SpringArm->bEnableCameraRotationLag = true;
	SpringArm->CameraLagSpeed = 6.0f;
	SpringArm->CameraRotationLagSpeed = 8.0f;
	SpringArm->bUsePawnControlRotation = false;
	SpringArm->bInheritPitch = true;
	SpringArm->bInheritYaw = true;
	SpringArm->bInheritRoll = false;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;
	Camera->FieldOfView = 95.0f;

	FlightComponent = CreateDefaultSubobject<UUWFlightComponent>(TEXT("FlightComponent"));
}

void AUWFlightPawnBase::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	// Intentionally empty: bind Enhanced Input in Blueprint child.
}

// =========================================================================
// Input wrappers
// =========================================================================

void AUWFlightPawnBase::Input_Throttle(float Value)
{
	if (FlightComponent)
	{
		// Value is expected to be normalised 0..1 from Enhanced Input; scale to MaxThrottle.
		const float ClampedValue = FMath::Clamp(Value, 0.0f, 1.0f);
		FlightComponent->SetThrottle(ClampedValue * FlightComponent->Config.MaxThrottle);
	}
}

void AUWFlightPawnBase::Input_Yaw(float Value)
{
	if (FlightComponent) FlightComponent->SetYaw(Value);
}

void AUWFlightPawnBase::Input_Pitch(float Value)
{
	if (FlightComponent) FlightComponent->SetPitch(Value);
}

void AUWFlightPawnBase::Input_Roll(float Value)
{
	if (FlightComponent) FlightComponent->SetRoll(Value);
}

void AUWFlightPawnBase::Input_BoostPressed()
{
	if (FlightComponent) FlightComponent->EngageBoost();
}

void AUWFlightPawnBase::Input_BoostReleased()
{
	if (FlightComponent) FlightComponent->DisengageBoost();
}
