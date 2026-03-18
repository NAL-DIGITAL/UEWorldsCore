// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "UWLaserEmitter.generated.h"

class UStaticMeshComponent;
class AUWLaserMirror;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWLaserBeamHitDelegate, AUWLaserEmitter*, Emitter, AActor*, HitActor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWLaserBeamBlockedDelegate, AUWLaserEmitter*, Emitter);

/**
 * UWLaserEmitter - Emits a laser beam that can be blocked or redirected by mirrors.
 * Line trace based with chain reflection support via AUWLaserMirror.
 * Optional damage-per-second for trap lasers.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWLaserEmitter : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWLaserEmitter();

	// ========== Components ==========

	/** Network optimization component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	/** Visual mesh for the emitter */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> EmitterMesh;

	// ========== Settings ==========

	/** Direction the beam is emitted (local space) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LaserEmitter|Settings")
	FVector BeamDirection = FVector(1.0f, 0.0f, 0.0f);

	/** Maximum length of the beam before it fades */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LaserEmitter|Settings", meta = (ClampMin = "100.0"))
	float MaxBeamLength = 5000.0f;

	/** Whether the emitter is currently active */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LaserEmitter|State", ReplicatedUsing = OnRep_IsEmitterActive)
	bool bIsEmitterActive = true;

	/** Color of the beam for visual representation */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LaserEmitter|Settings")
	FLinearColor BeamColor = FLinearColor::Red;

	/** Width of the beam for visual representation */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LaserEmitter|Settings", meta = (ClampMin = "0.1"))
	float BeamWidth = 2.0f;

	/** Damage applied per second to actors the beam hits (0 = no damage) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LaserEmitter|Settings", meta = (ClampMin = "0.0"))
	float DamagePerSecond = 0.0f;

	// ========== State (Read Only) ==========

	/** World-space end point of the beam (after reflections) */
	UPROPERTY(BlueprintReadOnly, Category = "UW LaserEmitter|State")
	FVector BeamEndPoint = FVector::ZeroVector;

	/** All beam segment endpoints including reflections */
	UPROPERTY(BlueprintReadOnly, Category = "UW LaserEmitter|State")
	TArray<FVector> BeamSegments;

	// ========== Functions ==========

	/** Set the emitter active state */
	UFUNCTION(BlueprintCallable, Category = "UW LaserEmitter|Control")
	void SetEmitterActive(bool bNewActive);

	/** Set the beam direction (local space) */
	UFUNCTION(BlueprintCallable, Category = "UW LaserEmitter|Control")
	void SetBeamDirection(FVector NewDirection);

	/** Get the final beam end point */
	UFUNCTION(BlueprintPure, Category = "UW LaserEmitter|State")
	FVector GetBeamEndPoint() const { return BeamEndPoint; }

	/** Get the actor at the beam end (nullptr if hits nothing or hits wall) */
	UFUNCTION(BlueprintPure, Category = "UW LaserEmitter|State")
	AActor* GetBeamHitActor() const;

	// ========== Events ==========

	/** Called when the beam hits an actor (fires every tick the beam touches it) */
	UPROPERTY(BlueprintAssignable, Category = "UW LaserEmitter|Events")
	FUWLaserBeamHitDelegate OnBeamHit;

	/** Called when the beam is blocked (hits a non-mirror solid) */
	UPROPERTY(BlueprintAssignable, Category = "UW LaserEmitter|Events")
	FUWLaserBeamBlockedDelegate OnBeamBlocked;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW LaserEmitter|Events", meta = (DisplayName = "On Beam Hit"))
	void K2_OnBeamHit(AActor* HitActor);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW LaserEmitter|Events", meta = (DisplayName = "On Beam Blocked"))
	void K2_OnBeamBlocked();

	/** Blueprint event to update beam visuals (particles, debug lines, etc.) */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW LaserEmitter|Events", meta = (DisplayName = "On Beam Updated"))
	void K2_OnBeamUpdated(const TArray<FVector>& Segments);

	UFUNCTION()
	void OnRep_IsEmitterActive();

private:
	/** The actor currently at the beam endpoint */
	UPROPERTY()
	TWeakObjectPtr<AActor> BeamHitActor;

	/** Maximum number of mirror reflections to prevent infinite loops */
	static constexpr int32 MaxReflections = 16;

	/** Perform the beam trace with mirror reflections */
	void UpdateBeamTrace(float DeltaTime);

	/** Apply damage to the hit actor if DamagePerSecond > 0 */
	void ApplyBeamDamage(AActor* HitActor, float DeltaTime);

	/** Cached default active state */
	bool bDefaultActive = true;
};
