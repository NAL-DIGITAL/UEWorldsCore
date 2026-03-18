// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "UWCampfire.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UPointLightComponent;
class UParticleSystemComponent;
class USceneComponent;

/**
 * State of the campfire.
 */
UENUM(BlueprintType)
enum class EUWCampfireState : uint8
{
	Unlit,
	Lit,
	Dying,
	Extinguished
};

// Delegates
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWFireLitDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWFireExtinguishedDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWFuelAddedDelegate, float, FuelAmount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWCookingCompleteDelegate, FName, ItemID);

/**
 * Interactive campfire — provides warmth, light, and cooking.
 * Burns fuel over time, transitions through Lit → Dying → Extinguished states.
 * Warms nearby players via UUWSurvivalStatsComponent and supports cooking items.
 */
UCLASS()
class UWGAMEPLAY_API AUWCampfire : public AActor
{
	GENERATED_BODY()

public:
	AUWCampfire();

	// ========== Components ==========

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Campfire")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Campfire")
	TObjectPtr<UStaticMeshComponent> FireMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Campfire")
	TObjectPtr<USphereComponent> WarmthRadius;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Campfire")
	TObjectPtr<UPointLightComponent> LightComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Campfire")
	TObjectPtr<UParticleSystemComponent> FireParticle;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Campfire")
	TObjectPtr<USphereComponent> CookingCollision;

	// ========== Properties ==========

	/** Current fire state (replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_FireState, BlueprintReadOnly, Category = "UW|Campfire")
	EUWCampfireState FireState = EUWCampfireState::Unlit;

	/** Total fuel duration in seconds (initial burn time when fully fueled) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Campfire", meta = (ClampMin = "1.0"))
	float FuelDuration = 120.0f;

	/** Current fuel remaining (replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentFuel, BlueprintReadOnly, Category = "UW|Campfire")
	float CurrentFuel = 0.0f;

	/** Maximum fuel this campfire can hold */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Campfire", meta = (ClampMin = "1.0"))
	float MaxFuel = 300.0f;

	/** Temperature added to nearby players (degrees) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Campfire", meta = (ClampMin = "0.0"))
	float WarmthAmount = 10.0f;

	/** Light intensity when fully lit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Campfire", meta = (ClampMin = "0.0"))
	float LightIntensity = 5000.0f;

	/** Seconds to cook an item */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Campfire", meta = (ClampMin = "1.0"))
	float CookingTime = 10.0f;

	/** Can this fire be relit after being extinguished? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Campfire")
	bool bCanBeRelit = true;

	/** Fuel added per fuel item */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Campfire", meta = (ClampMin = "1.0"))
	float FuelPerItem = 60.0f;

	/** Gameplay tag for the required fuel type */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Campfire")
	FGameplayTag RequiredFuelTag;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWFireLitDelegate OnFireLit;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWFireExtinguishedDelegate OnFireExtinguished;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWFuelAddedDelegate OnFuelAdded;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWCookingCompleteDelegate OnCookingComplete;

	// ========== Functions ==========

	/** Light the fire. Returns true if successful (requires fuel > 0). */
	UFUNCTION(BlueprintCallable, Category = "UW|Campfire")
	bool LightFire();

	/** Extinguish the fire */
	UFUNCTION(BlueprintCallable, Category = "UW|Campfire")
	void ExtinguishFire();

	/** Add raw fuel amount */
	UFUNCTION(BlueprintCallable, Category = "UW|Campfire")
	void AddFuel(float Amount);

	/** Try to add a fuel item. Returns true if the item tag matched and fuel was added. */
	UFUNCTION(BlueprintCallable, Category = "UW|Campfire")
	bool TryAddFuelItem(AActor* Provider, FGameplayTag ItemTag);

	/** Start cooking an item by ID */
	UFUNCTION(BlueprintCallable, Category = "UW|Campfire")
	void StartCooking(FName InputItemID);

	/** Get fuel as a 0-1 percentage */
	UFUNCTION(BlueprintPure, Category = "UW|Campfire")
	float GetFuelPercent() const;

	/** Is the fire currently lit (Lit or Dying)? */
	UFUNCTION(BlueprintPure, Category = "UW|Campfire")
	bool IsLit() const;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	/** Timer handle for cooking */
	FTimerHandle CookingTimerHandle;

	/** Item currently being cooked */
	FName CurrentCookingItemID;

	/** Whether cooking is in progress */
	bool bIsCooking = false;

	/** Fuel threshold below which fire enters Dying state (percentage of FuelDuration) */
	static constexpr float DyingFuelPercent = 0.15f;

	/** Update fire state based on current fuel */
	void UpdateFireState();

	/** Apply warmth to overlapping pawns */
	void ApplyWarmthToNearbyPawns();

	/** Update light intensity based on fuel state */
	void UpdateLightIntensity();

	/** Update particle effects based on fire state */
	void UpdateFireEffects();

	/** Called when cooking timer completes */
	void OnCookingFinished();

	/** Overlap callbacks for warmth radius */
	UFUNCTION()
	void OnWarmthOverlapBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
		bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnWarmthOverlapEnd(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	/** Set of pawns currently within warmth radius */
	TSet<TWeakObjectPtr<APawn>> WarmthOverlappingPawns;

	UFUNCTION()
	void OnRep_FireState();

	UFUNCTION()
	void OnRep_CurrentFuel();

	/** Set fire state and handle transitions */
	void SetFireState(EUWCampfireState NewState);
};
