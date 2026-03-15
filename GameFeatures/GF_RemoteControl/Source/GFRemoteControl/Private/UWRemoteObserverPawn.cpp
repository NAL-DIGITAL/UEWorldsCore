// Copyright NALWorlds Team. All Rights Reserved.

#include "UWRemoteObserverPawn.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "ImageUtils.h"
#include "Serialization/MemoryWriter.h"

AUWRemoteObserverPawn::AUWRemoteObserverPawn()
{
	PrimaryActorTick.bCanEverTick = true;

	// Root scene component
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// Camera
	CameraComp = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	CameraComp->SetupAttachment(Root);

	// Scene capture for screenshots
	SceneCaptureComp = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("SceneCapture"));
	SceneCaptureComp->SetupAttachment(CameraComp);
	SceneCaptureComp->bCaptureEveryFrame = false;
	SceneCaptureComp->bCaptureOnMovement = false;

	// Invisible, no collision
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);

	// No AI possession, no player possession by default
	AutoPossessAI = EAutoPossessAI::Disabled;
	AutoPossessPlayer = EAutoReceiveInput::Disabled;
}

void AUWRemoteObserverPawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bIsOrbiting)
	{
		OrbitAngle += OrbitSpeed * DeltaTime;
		if (OrbitAngle > 360.0f) OrbitAngle -= 360.0f;

		const float Rad = FMath::DegreesToRadians(OrbitAngle);
		FVector NewLocation = OrbitCenter + FVector(
			FMath::Cos(Rad) * OrbitRadius,
			FMath::Sin(Rad) * OrbitRadius,
			0.0f // Orbit on same Z plane
		);
		// Keep current Z height
		NewLocation.Z = GetActorLocation().Z;
		SetActorLocation(NewLocation);

		// Look at orbit center
		FVector Direction = OrbitCenter - NewLocation;
		if (!Direction.IsNearlyZero())
		{
			SetActorRotation(Direction.Rotation());
		}
	}
	else if (bIsMoving)
	{
		const FVector CurrentLocation = GetActorLocation();
		const FVector NewLocation = FMath::VInterpConstantTo(
			CurrentLocation, MoveTarget, DeltaTime, FlySpeed);

		SetActorLocation(NewLocation);

		if (FVector::Dist(NewLocation, MoveTarget) <= ArrivalThreshold)
		{
			SetActorLocation(MoveTarget);
			bIsMoving = false;
			UE_LOG(LogTemp, Log, TEXT("UWRemoteObserver: Arrived at target"));
		}
	}
}

void AUWRemoteObserverPawn::MoveTo(const FVector& Target)
{
	StopOrbit();
	MoveTarget = Target;
	bIsMoving = true;
	UE_LOG(LogTemp, Log, TEXT("UWRemoteObserver: Moving to (%.1f, %.1f, %.1f)"),
		Target.X, Target.Y, Target.Z);
}

void AUWRemoteObserverPawn::LookAt(const FVector& Target)
{
	FVector Direction = Target - GetActorLocation();
	if (!Direction.IsNearlyZero())
	{
		SetActorRotation(FRotationMatrix::MakeFromX(Direction).Rotator());
	}
}

void AUWRemoteObserverPawn::OrbitAround(const FVector& Center, float Radius, float Speed)
{
	bIsMoving = false;
	OrbitCenter = Center;
	OrbitRadius = Radius;
	OrbitSpeed = Speed;
	bIsOrbiting = true;

	// Calculate initial angle from current position
	FVector Offset = GetActorLocation() - Center;
	OrbitAngle = FMath::RadiansToDegrees(FMath::Atan2(Offset.Y, Offset.X));

	UE_LOG(LogTemp, Log, TEXT("UWRemoteObserver: Orbiting (%.1f, %.1f, %.1f) radius=%.1f speed=%.1f"),
		Center.X, Center.Y, Center.Z, Radius, Speed);
}

void AUWRemoteObserverPawn::StopOrbit()
{
	bIsOrbiting = false;
}

TArray<uint8> AUWRemoteObserverPawn::CaptureScreenshot(int32 Width, int32 Height)
{
	TArray<uint8> PNGData;

	if (Width <= 0 || Height <= 0)
	{
		UE_LOG(LogTemp, Error, TEXT("UWRemoteObserver: Invalid screenshot dimensions %dx%d"), Width, Height);
		return PNGData;
	}

	EnsureRenderTarget(Width, Height);

	if (!RenderTarget || !SceneCaptureComp)
	{
		UE_LOG(LogTemp, Error, TEXT("UWRemoteObserver: Missing render target or scene capture"));
		return PNGData;
	}

	SceneCaptureComp->TextureTarget = RenderTarget;
	SceneCaptureComp->CaptureScene();

	FMemoryWriter MemWriter(PNGData);
	FImageUtils::ExportRenderTarget2DAsPNG(RenderTarget, MemWriter);

	UE_LOG(LogTemp, Log, TEXT("UWRemoteObserver: Captured screenshot %dx%d (%d bytes)"),
		Width, Height, PNGData.Num());

	return PNGData;
}

void AUWRemoteObserverPawn::EnsureRenderTarget(int32 Width, int32 Height)
{
	if (RenderTarget && RenderTarget->SizeX == Width && RenderTarget->SizeY == Height)
	{
		return;
	}

	RenderTarget = NewObject<UTextureRenderTarget2D>(this);
	RenderTarget->RenderTargetFormat = ETextureRenderTargetFormat::RTF_RGBA8;
	RenderTarget->InitAutoFormat(Width, Height);
	RenderTarget->UpdateResourceImmediate(true);

	UE_LOG(LogTemp, Log, TEXT("UWRemoteObserver: Created render target %dx%d"), Width, Height);
}
