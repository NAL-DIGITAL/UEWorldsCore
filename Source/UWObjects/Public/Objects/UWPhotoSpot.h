// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "UWPhotoSpot.generated.h"

class UStaticMeshComponent;
class USceneComponent;
class USphereComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPhotoSpotPhotoTakenDelegate, APawn*, Photographer, FText, LocationName);

/**
 * UWPhotoSpot - Designated photo opportunity location with a suggested camera angle.
 * Players entering the detection volume can take a photo for score rewards.
 * Optionally shows a ghost camera guide indicating the suggested framing.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWPhotoSpot : public AActor
{
	GENERATED_BODY()

public:
	AUWPhotoSpot();

	// ========== Components ==========

	/** Root scene component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Visual marker on the ground (decal or small mesh) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> SpotMarker;

	/** Scene component representing the suggested camera position and rotation */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SuggestedCamera;

	/** Detection volume — triggers when a player enters */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> DetectionVolume;

	// ========== Settings ==========

	/** Tag categorizing this photo spot (e.g. UW.Photo.Scenic) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PhotoSpot|Settings")
	FGameplayTag PhotoTag;

	/** Display name for this location (e.g. "Sunset Overlook") */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PhotoSpot|Settings")
	FText LocationName;

	/** Whether to show the ghost camera guide to the player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PhotoSpot|Settings")
	bool bShowCameraGuide = true;

	/** Suggested field of view for the photo */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PhotoSpot|Settings", meta = (ClampMin = "30.0", ClampMax = "170.0"))
	float SuggestedFOV = 90.0f;

	/** If true, each player can only take a photo here once */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PhotoSpot|Settings")
	bool bCanOnlyPhotoOnce = false;

	/** Score reward for taking a photo here */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PhotoSpot|Settings", meta = (ClampMin = "0"))
	int32 ScoreReward = 10;

	// ========== Functions ==========

	/** Attempt to take a photo at this spot. Returns true if successful. */
	UFUNCTION(BlueprintCallable, Category = "UW PhotoSpot|Control")
	bool TakePhoto(APawn* Photographer);

	/** Check if a specific pawn has already photographed this spot */
	UFUNCTION(BlueprintPure, Category = "UW PhotoSpot|Query")
	bool HasPhotographed(APawn* Pawn) const;

	/** Get the suggested camera transform (world space) */
	UFUNCTION(BlueprintPure, Category = "UW PhotoSpot|Query")
	FTransform GetSuggestedCameraTransform() const;

	// ========== Events ==========

	/** Fired when a photo is taken */
	UPROPERTY(BlueprintAssignable, Category = "UW PhotoSpot|Events")
	FUWPhotoSpotPhotoTakenDelegate OnPhotoTaken;

protected:
	virtual void BeginPlay() override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW PhotoSpot|Events", meta = (DisplayName = "On Photo Taken"))
	void K2_OnPhotoTaken(APawn* Photographer, const FText& InLocationName);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW PhotoSpot|Events", meta = (DisplayName = "On Player Entered Photo Zone"))
	void K2_OnPlayerEnteredPhotoZone(APawn* Pawn);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW PhotoSpot|Events", meta = (DisplayName = "On Player Left Photo Zone"))
	void K2_OnPlayerLeftPhotoZone(APawn* Pawn);

	UFUNCTION()
	void OnDetectionVolumeBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnDetectionVolumeEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

private:
	/** Set of pawns that have already photographed this spot */
	TSet<TWeakObjectPtr<APawn>> Photographers;
};
