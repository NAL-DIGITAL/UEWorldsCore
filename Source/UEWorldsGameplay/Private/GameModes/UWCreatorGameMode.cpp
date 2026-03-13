// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWCreatorGameMode.h"
#include "Creator/UWCreatorPawn.h"

AUWCreatorGameMode::AUWCreatorGameMode()
{
	DefaultPawnClass = AUWCreatorPawn::StaticClass();
	bPauseable = false;
}

void AUWCreatorGameMode::BeginPlay()
{
	Super::BeginPlay();

	UE_LOG(LogTemp, Log, TEXT("UW Creator Game Mode started. HTTP port: %d, AutoStart: %s"),
		HttpServerPort, bAutoStartServer ? TEXT("true") : TEXT("false"));

	K2_OnCreatorModeStarted();
}

void AUWCreatorGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UE_LOG(LogTemp, Log, TEXT("UW Creator Game Mode ended."));

	Super::EndPlay(EndPlayReason);
}

FVector AUWCreatorGameMode::SnapToGrid(FVector Location) const
{
	if (!bEnableGridSnapping || GridSize <= 0.0f)
	{
		return Location;
	}

	return FVector(
		FMath::RoundToFloat(Location.X / GridSize) * GridSize,
		FMath::RoundToFloat(Location.Y / GridSize) * GridSize,
		FMath::RoundToFloat(Location.Z / GridSize) * GridSize
	);
}

FRotator AUWCreatorGameMode::SnapRotation(FRotator Rotation) const
{
	if (!bEnableGridSnapping || RotationSnap <= 0.0f)
	{
		return Rotation;
	}

	return FRotator(
		FMath::RoundToFloat(Rotation.Pitch / RotationSnap) * RotationSnap,
		FMath::RoundToFloat(Rotation.Yaw / RotationSnap) * RotationSnap,
		FMath::RoundToFloat(Rotation.Roll / RotationSnap) * RotationSnap
	);
}
