// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"
#include "UWIceSurface.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class UPhysicalMaterial;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWIceSurfaceDelegate, AUWIceSurface*, Surface, AActor*, Actor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWIceBrokenDelegate, AUWIceSurface*, Surface);

/**
 * UWIceSurface - Slippery physics surface primitive.
 * Characters on this surface have reduced friction, causing sliding.
 * Can optionally be breakable.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWIceSurface : public AUWPrimitive, public IUWDamageable
{
	GENERATED_BODY()

public:
	AUWIceSurface();

	// ========== Components ==========

	/** Ice surface mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> IceMesh;

	/** Overlap volume for detecting actors on the surface */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> SurfaceOverlap;

	// ========== Settings ==========

	/** Ground friction on the ice surface (default ice is very slippery) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW IceSurface|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Friction = 0.05f;

	/** Acceleration applied in the character's current movement direction on ice */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW IceSurface|Settings", meta = (ClampMin = "0.0"))
	float SlideAcceleration = 200.0f;

	/** If true, the ice can be broken by damage */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW IceSurface|Settings")
	bool bBreakable = false;

	/** Health of the ice surface when breakable */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW IceSurface|Settings", meta = (EditCondition = "bBreakable", ClampMin = "1.0"))
	float BreakHealth = 100.0f;

	// ========== State ==========

	/** Current health */
	UPROPERTY(BlueprintReadOnly, Category = "UW IceSurface|State", ReplicatedUsing = OnRep_CurrentHealth)
	float CurrentHealth;

	/** Is the ice broken? */
	UPROPERTY(BlueprintReadOnly, Category = "UW IceSurface|State", Replicated)
	bool bIsBroken = false;

	/** Is the ice broken? */
	UFUNCTION(BlueprintPure, Category = "UW IceSurface|State")
	bool IsBroken() const { return bIsBroken; }

	// ========== Events ==========

	/** Called when an actor steps onto the ice */
	UPROPERTY(BlueprintAssignable, Category = "UW IceSurface|Events")
	FUWIceSurfaceDelegate OnActorOnIce;

	/** Called when the ice breaks */
	UPROPERTY(BlueprintAssignable, Category = "UW IceSurface|Events")
	FUWIceBrokenDelegate OnIceBroken;

	// ========== IUWDamageable ==========
	virtual float ApplyDamage_Implementation(const FUWDamageContext& Context) override;
	virtual float GetResistance_Implementation(FGameplayTag DamageType) const override;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event when actor steps on ice */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW IceSurface|Events", meta = (DisplayName = "On Actor On Ice"))
	void K2_OnActorOnIce(AActor* Actor);

	/** Blueprint event when ice breaks */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW IceSurface|Events", meta = (DisplayName = "On Ice Broken"))
	void K2_OnIceBroken();

	UFUNCTION()
	void OnRep_CurrentHealth();

private:
	/** Original friction values for actors on ice (to restore when they leave) */
	TMap<TWeakObjectPtr<AActor>, float> OriginalFriction;

	UFUNCTION()
	void OnSurfaceOverlapBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnSurfaceOverlapEnd(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	/** Apply ice friction to an actor */
	void ApplyIceFriction(AActor* Actor);

	/** Restore normal friction to an actor */
	void RestoreFriction(AActor* Actor);

	/** Break the ice surface */
	void BreakIce(const FUWDamageContext& FinalHit);
};
