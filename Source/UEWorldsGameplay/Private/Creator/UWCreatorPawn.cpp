// Copyright NALWorlds Team. All Rights Reserved.

#include "Creator/UWCreatorPawn.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/FloatingPawnMovement.h"

AUWCreatorPawn::AUWCreatorPawn()
{
	// Camera setup
	CreatorCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("CreatorCamera"));
	CreatorCamera->SetupAttachment(RootComponent);
	CreatorCamera->SetFieldOfView(CameraFOV);
	CreatorCamera->bUsePawnControlRotation = true;

	// Floating movement already set up by SpectatorPawn — tune defaults
	if (UFloatingPawnMovement* Movement = Cast<UFloatingPawnMovement>(GetMovementComponent()))
	{
		Movement->MaxSpeed = 1200.0f;
		Movement->Acceleration = 4000.0f;
		Movement->Deceleration = 8000.0f;
	}

	// No collision for creator fly-cam
	bCollideWhenPlacing = false;
}

void AUWCreatorPawn::BeginPlay()
{
	Super::BeginPlay();

	if (CreatorCamera)
	{
		CreatorCamera->SetFieldOfView(CameraFOV);
	}
}

void AUWCreatorPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	PlayerInputComponent->BindAction(TEXT("ScrollUp"), IE_Pressed, this, &AUWCreatorPawn::OnScrollUp);
	PlayerInputComponent->BindAction(TEXT("ScrollDown"), IE_Pressed, this, &AUWCreatorPawn::OnScrollDown);
}

void AUWCreatorPawn::AdjustSpeed(float Delta)
{
	SpeedMultiplier = FMath::Clamp(SpeedMultiplier + Delta, MinSpeed, MaxSpeed);

	if (UFloatingPawnMovement* Movement = Cast<UFloatingPawnMovement>(GetMovementComponent()))
	{
		Movement->MaxSpeed = 1200.0f * SpeedMultiplier;
	}
}

void AUWCreatorPawn::OnScrollUp()
{
	AdjustSpeed(SpeedStep);
}

void AUWCreatorPawn::OnScrollDown()
{
	AdjustSpeed(-SpeedStep);
}
