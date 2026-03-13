// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SpectatorPawn.h"
#include "UWCreatorPawn.generated.h"

class UCameraComponent;
class UFloatingPawnMovement;

/**
 * Free-fly spectator pawn for world creation mode.
 * WASD movement, mouse look, scroll-wheel speed adjustment.
 * No collision, no gravity, no damage.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWCreatorPawn : public ASpectatorPawn
{
	GENERATED_BODY()

public:
	AUWCreatorPawn();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCameraComponent> CreatorCamera;

	/** Current movement speed multiplier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Creator|Movement")
	float SpeedMultiplier = 1.0f;

	/** Min speed multiplier */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Creator|Movement")
	float MinSpeed = 0.1f;

	/** Max speed multiplier */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Creator|Movement")
	float MaxSpeed = 10.0f;

	/** Speed change per scroll step */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Creator|Movement")
	float SpeedStep = 0.25f;

	/** Camera FOV */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Creator|Camera")
	float CameraFOV = 90.0f;

	/** Adjust the movement speed by a delta multiplier value */
	UFUNCTION(BlueprintCallable, Category = "UW Creator|Movement")
	void AdjustSpeed(float Delta);

protected:
	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:
	void OnScrollUp();
	void OnScrollDown();
};
