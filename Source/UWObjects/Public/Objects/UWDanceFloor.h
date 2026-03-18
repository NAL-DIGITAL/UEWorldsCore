// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "UWDanceFloor.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class UPointLightComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWDanceFloorDancerJoinedDelegate, APawn*, Dancer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWDanceFloorDancerLeftDelegate, APawn*, Dancer);

/**
 * UWDanceFloor - Area that triggers dance animations and syncs with music.
 * Pawns entering the dance volume are tracked as dancers. A point light
 * pulses with a configurable speed to create a dance-floor atmosphere.
 * Can optionally sync pulse to the nearest AUWMusicPlayer.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWDanceFloor : public AActor
{
	GENERATED_BODY()

public:
	AUWDanceFloor();

	// ========== Components ==========

	/** Root scene component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Floor mesh visual */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> FloorMesh;

	/** Volume that detects dancers */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> DanceVolume;

	/** Pulsing light for the dance floor */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPointLightComponent> FloorLight;

	// ========== Settings ==========

	/** Animation style tags available on this dance floor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW DanceFloor|Settings")
	TArray<FGameplayTag> DanceAnimations;

	/** Whether to sync light pulse to the nearest AUWMusicPlayer */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW DanceFloor|Settings")
	bool bSyncToMusic = true;

	/** Whether to pick a random dance animation from the list */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW DanceFloor|Settings")
	bool bRandomDance = true;

	/** Color of the floor light */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW DanceFloor|Settings")
	FLinearColor LightColor = FLinearColor(0.5f, 0.0f, 1.0f, 1.0f);

	/** Speed of the light pulse (cycles per second) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW DanceFloor|Settings", meta = (ClampMin = "0.1"))
	float LightPulseSpeed = 2.0f;

	/** Whether the dance floor is active on BeginPlay */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW DanceFloor|Settings")
	bool bAutoActivate = true;

	/** Whether the dance floor is currently active */
	UPROPERTY(BlueprintReadOnly, Category = "UW DanceFloor|State", ReplicatedUsing = OnRep_IsActive)
	bool bIsActive = true;

	// ========== Functions ==========

	/** Activate the dance floor */
	UFUNCTION(BlueprintCallable, Category = "UW DanceFloor|Control")
	void Activate();

	/** Deactivate the dance floor */
	UFUNCTION(BlueprintCallable, Category = "UW DanceFloor|Control")
	void Deactivate();

	/** Is the dance floor currently active? */
	UFUNCTION(BlueprintPure, Category = "UW DanceFloor|Query")
	bool IsActive() const { return bIsActive; }

	/** Get the number of pawns currently on the dance floor */
	UFUNCTION(BlueprintPure, Category = "UW DanceFloor|Query")
	int32 GetDancerCount() const;

	// ========== Events ==========

	/** Fired when a pawn enters the dance floor */
	UPROPERTY(BlueprintAssignable, Category = "UW DanceFloor|Events")
	FUWDanceFloorDancerJoinedDelegate OnDancerJoined;

	/** Fired when a pawn leaves the dance floor */
	UPROPERTY(BlueprintAssignable, Category = "UW DanceFloor|Events")
	FUWDanceFloorDancerLeftDelegate OnDancerLeft;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW DanceFloor|Events", meta = (DisplayName = "On Dancer Joined"))
	void K2_OnDancerJoined(APawn* Dancer);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW DanceFloor|Events", meta = (DisplayName = "On Dancer Left"))
	void K2_OnDancerLeft(APawn* Dancer);

	UFUNCTION()
	void OnRep_IsActive();

	UFUNCTION()
	void OnDanceVolumeBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnDanceVolumeEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

private:
	/** Currently dancing pawns */
	TArray<TWeakObjectPtr<APawn>> CurrentDancers;

	/** Accumulated time for pulse animation */
	float PulseAccumulator = 0.0f;

	/** Base light intensity cached from the FloorLight component */
	float BaseLightIntensity = 5000.0f;

	/** Add a dancer to the list and fire events */
	void AddDancer(APawn* Pawn);

	/** Remove a dancer from the list and fire events */
	void RemoveDancer(APawn* Pawn);

	/** Clean up any stale (destroyed) weak pointers from CurrentDancers */
	void CleanupStaleDancers();

	/** Check if the nearest music player is currently playing */
	bool IsNearestMusicPlayerPlaying() const;

	/** Pick a dance animation tag from the available list */
	FGameplayTag PickDanceAnimation() const;
};
