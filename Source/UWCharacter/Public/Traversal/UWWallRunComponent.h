// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWWallRunComponent.generated.h"

UENUM(BlueprintType)
enum class EUWWallRunSide : uint8
{
	None,
	Left,
	Right
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWWallRunStateDelegate, bool, bIsWallRunning, EUWWallRunSide, Side);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWWallJumpDelegate);

/**
 * UUWWallRunComponent — Wall running mechanic for characters.
 *
 * When the character is moving fast enough near a wall, a line trace detects the surface
 * and the character enters wall run mode. The character runs along the wall with reduced
 * gravity until they jump off, the timer expires, or they slow down.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWCHARACTER_API UUWWallRunComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWWallRunComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	// ========== Settings ==========

	/** Speed along the wall surface during wall run */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|WallRun")
	float WallRunSpeed = 600.0f;

	/** Maximum wall run duration in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|WallRun", meta = (ClampMin = "0.1"))
	float MaxWallRunTime = 2.0f;

	/** Force applied when wall jumping off (local space: X=away from wall, Z=up) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|WallRun")
	FVector WallJumpForce = FVector(600.0f, 0.0f, 500.0f);

	/** Minimum character speed required to initiate a wall run */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|WallRun", meta = (ClampMin = "0.0"))
	float MinRequiredSpeed = 300.0f;

	/** Distance from the character to detect walls */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|WallRun", meta = (ClampMin = "1.0"))
	float WallDetectionDistance = 50.0f;

	/** Gravity scale during wall run */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|WallRun", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WallRunGravityScale = 0.1f;

	/** Cooldown after ending a wall run before another can start */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|WallRun", meta = (ClampMin = "0.0"))
	float WallRunCooldown = 0.3f;

	// ========== State ==========

	/** Whether the character is currently wall running */
	UPROPERTY(ReplicatedUsing = OnRep_bIsWallRunning, BlueprintReadOnly, Category = "UW|WallRun|State")
	bool bIsWallRunning = false;

	/** Normal of the wall being run on */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW|WallRun|State")
	FVector WallNormal = FVector::ZeroVector;

	/** Which side of the character the wall is on */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW|WallRun|State")
	EUWWallRunSide WallSide = EUWWallRunSide::None;

	// ========== Functions ==========

	/** Attempt to wall jump off the current wall */
	UFUNCTION(BlueprintCallable, Category = "UW|WallRun")
	bool WallJump();

	/** End the current wall run without jumping */
	UFUNCTION(BlueprintCallable, Category = "UW|WallRun")
	void EndWallRun();

	UFUNCTION(BlueprintPure, Category = "UW|WallRun")
	bool IsWallRunning() const { return bIsWallRunning; }

	UFUNCTION(BlueprintPure, Category = "UW|WallRun")
	float GetWallRunTimeRemaining() const;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|WallRun|Events")
	FUWWallRunStateDelegate OnWallRunStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|WallRun|Events")
	FUWWallJumpDelegate OnWallJumped;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_bIsWallRunning();

	/** Called when the character lands */
	UFUNCTION()
	void OnLanded(const FHitResult& Hit);

private:
	/** Accumulated wall run time */
	float CurrentWallRunTime = 0.0f;

	/** Timestamp of last wall run end for cooldown */
	float LastWallRunEndTime = -100.0f;

	/** Cached default gravity scale */
	float CachedGravityScale = 1.0f;

	/** Check if the character meets speed requirement */
	bool HasSufficientSpeed() const;

	/** Perform wall detection traces (left and right) */
	bool DetectWall(FHitResult& OutHit, EUWWallRunSide& OutSide) const;

	/** Begin wall running on the detected wall */
	void BeginWallRun(const FHitResult& WallHit, EUWWallRunSide Side);

	/** Apply wall run movement along the wall surface */
	void ApplyWallRunMovement(float DeltaTime);

	/** Check if the wall is still present */
	bool IsWallStillPresent() const;

	/** Check cooldown */
	bool IsOnCooldown() const;
};
