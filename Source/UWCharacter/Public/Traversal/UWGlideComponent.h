// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWGlideComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWGlideStateDelegate, bool, bIsGliding);

/**
 * UUWGlideComponent — Paraglider / glide mechanic for characters.
 *
 * When airborne and the player holds the glide input, gravity is reduced and
 * forward speed is maintained. Gliding can be limited by time or stamina drain.
 * Requires a minimum deployment height above ground.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWCHARACTER_API UUWGlideComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWGlideComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	// ========== Settings ==========

	/** Gravity scale applied during gliding (0 = no gravity, 1 = normal) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Glide", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GlideGravityScale = 0.15f;

	/** Forward speed applied during gliding (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Glide")
	float GlideForwardSpeed = 800.0f;

	/** Maximum time the character can glide in seconds (0 = unlimited) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Glide", meta = (ClampMin = "0.0"))
	float MaxGlideTime = 30.0f;

	/** Minimum height above ground required to deploy the glider */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Glide", meta = (ClampMin = "0.0"))
	float DeployMinHeight = 300.0f;

	/** Stamina drain per second while gliding (0 = no stamina cost) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Glide", meta = (ClampMin = "0.0"))
	float StaminaDrainRate = 0.0f;

	/** Vertical descent speed cap during glide (negative = downward) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Glide")
	float MaxDescentSpeed = -200.0f;

	// ========== State ==========

	/** Whether the character is currently gliding */
	UPROPERTY(ReplicatedUsing = OnRep_bIsGliding, BlueprintReadOnly, Category = "UW|Glide|State")
	bool bIsGliding = false;

	// ========== Functions ==========

	/** Deploy the glider. Fails if not airborne or below minimum height. */
	UFUNCTION(BlueprintCallable, Category = "UW|Glide")
	bool DeployGlider();

	/** Retract the glider */
	UFUNCTION(BlueprintCallable, Category = "UW|Glide")
	void RetractGlider();

	UFUNCTION(BlueprintPure, Category = "UW|Glide")
	bool CanDeploy() const;

	UFUNCTION(BlueprintPure, Category = "UW|Glide")
	float GetGlideTimeRemaining() const;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|Glide|Events")
	FUWGlideStateDelegate OnGlideStateChanged;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_bIsGliding();

	/** Called when the character lands */
	UFUNCTION()
	void OnLanded(const FHitResult& Hit);

private:
	/** Accumulated glide time */
	float CurrentGlideTime = 0.0f;

	/** Cached default gravity scale to restore */
	float CachedGravityScale = 1.0f;

	/** Check the height above ground via trace */
	float GetHeightAboveGround() const;

	/** Apply glide movement (forward speed + capped descent) */
	void ApplyGlideMovement(float DeltaTime);

	/** Drain stamina from the owning character */
	void DrainStamina(float DeltaTime);
};
