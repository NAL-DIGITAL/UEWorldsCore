// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWTargetDummy.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWTargetHitDelegate, AUWTargetDummy*, Target, AActor*, HitBy, float, Damage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWTargetDestroyedDelegate, AUWTargetDummy*, Target);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWTargetResetDelegate, AUWTargetDummy*, Target);

/**
 * UWTargetDummy - Shootable/damageable target with scoring.
 * Can optionally move back and forth, resets after being hit, and tracks points.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWTargetDummy : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWTargetDummy();

	// ========== Components ==========

	/** Target visual mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> TargetMesh;

	/** Hit detection box */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> HitBox;

	// ========== Settings ==========

	/** Points awarded per hit */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW TargetDummy|Settings", meta = (ClampMin = "1"))
	int32 PointValue = 10;

	/** If true, target moves back and forth */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW TargetDummy|Settings")
	bool bMoving = false;

	/** Movement speed (units/sec) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW TargetDummy|Settings", meta = (EditCondition = "bMoving", ClampMin = "0.0"))
	float MoveSpeed = 200.0f;

	/** Movement range (units from origin) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW TargetDummy|Settings", meta = (EditCondition = "bMoving", ClampMin = "0.0"))
	float MoveRange = 300.0f;

	/** If true, target resets after being hit (pops back up) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW TargetDummy|Settings")
	bool bResetAfterHit = true;

	/** Delay before resetting after hit */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW TargetDummy|Settings", meta = (EditCondition = "bResetAfterHit", ClampMin = "0.0"))
	float ResetDelay = 2.0f;

	/** Maximum health before destruction */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW TargetDummy|Settings", meta = (ClampMin = "1.0"))
	float MaxHealth = 100.0f;

	// ========== State ==========

	/** Whether the target has been hit (is "down") */
	UPROPERTY(BlueprintReadOnly, Category = "UW TargetDummy|State", ReplicatedUsing = OnRep_IsHit)
	bool bIsHit = false;

	/** Current health */
	UPROPERTY(BlueprintReadOnly, Category = "UW TargetDummy|State", ReplicatedUsing = OnRep_CurrentHealth)
	float CurrentHealth = 100.0f;

	/** Total points accumulated */
	UPROPERTY(BlueprintReadOnly, Category = "UW TargetDummy|State", Replicated)
	int32 TotalPoints = 0;

	/** Is the target currently hit/down? */
	UFUNCTION(BlueprintPure, Category = "UW TargetDummy|State")
	bool IsHit() const { return bIsHit; }

	/** Get current health ratio */
	UFUNCTION(BlueprintPure, Category = "UW TargetDummy|State")
	float GetHealthPercent() const { return MaxHealth > 0.0f ? CurrentHealth / MaxHealth : 0.0f; }

	// ========== Events ==========

	/** Called when target is hit */
	UPROPERTY(BlueprintAssignable, Category = "UW TargetDummy|Events")
	FUWTargetHitDelegate OnTargetHit;

	/** Called when target is destroyed (health reaches 0) */
	UPROPERTY(BlueprintAssignable, Category = "UW TargetDummy|Events")
	FUWTargetDestroyedDelegate OnTargetDestroyed;

	/** Called when target resets */
	UPROPERTY(BlueprintAssignable, Category = "UW TargetDummy|Events")
	FUWTargetResetDelegate OnTargetReset;

	// ========== Control ==========

	/** Apply damage to the target */
	UFUNCTION(BlueprintCallable, Category = "UW TargetDummy|Control")
	void ApplyDamageToTarget(float DamageAmount, AActor* DamageInstigator);

	/** Force reset the target */
	UFUNCTION(BlueprintCallable, Category = "UW TargetDummy|Control")
	void ResetTarget();

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW TargetDummy|Events", meta = (DisplayName = "On Target Hit"))
	void K2_OnTargetHit(AActor* HitBy, float Damage);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW TargetDummy|Events", meta = (DisplayName = "On Target Destroyed"))
	void K2_OnTargetDestroyed();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW TargetDummy|Events", meta = (DisplayName = "On Target Reset"))
	void K2_OnTargetReset();

	UFUNCTION()
	void OnRep_IsHit();

	UFUNCTION()
	void OnRep_CurrentHealth();

private:
	/** Origin location for movement */
	FVector OriginLocation = FVector::ZeroVector;

	/** Current movement direction (1 or -1) */
	float MoveDirection = 1.0f;

	/** Current movement offset */
	float CurrentMoveOffset = 0.0f;

	/** Timer handle for reset delay */
	FTimerHandle ResetTimerHandle;

	/** Process hit logic on authority */
	void ProcessHit(float DamageAmount, AActor* DamageInstigator);
};
