// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Map/UWMapTypes.h"
#include "UWMapMarkerComponent.generated.h"

class UUWMapSubsystem;

/**
 * UUWMapMarkerComponent — attach to any actor to auto-register it as a map marker.
 *
 * On BeginPlay (if bAutoRegister is true), the component builds an FUWMapMarker
 * from its properties and registers it with UUWMapSubsystem. On EndPlay, the marker
 * is automatically unregistered.
 *
 * Usage:
 *   Add to any actor in the level editor. Configure MarkerType, MarkerName, Color, etc.
 *   The subsystem handles position tracking automatically.
 */
UCLASS(ClassGroup = (UW), meta = (BlueprintSpawnableComponent, DisplayName = "UW Map Marker"))
class UWCOMMONUI_API UUWMapMarkerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWMapMarkerComponent();

	// ========== Configuration ==========

	/** Type of marker to display on the map. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	EUWMarkerType MarkerType = EUWMarkerType::POI;

	/** Display name shown on the map for this marker. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	FText MarkerName;

	/** Optional icon texture for the marker. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	TSoftObjectPtr<UTexture2D> MarkerIcon;

	/** Tint color for the marker icon. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	FLinearColor MarkerColor = FLinearColor::White;

	/** Visibility rule for this marker. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	EUWMarkerVisibility Visibility = EUWMarkerVisibility::Always;

	/** Range at which marker becomes visible (only used when Visibility == InRange). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker", meta = (ClampMin = "0.0", EditCondition = "Visibility == EUWMarkerVisibility::InRange"))
	float VisibleRange = 5000.0f;

	/** If true, the marker rotates to show the owning actor's facing direction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	bool bTrackRotation = false;

	/** If true, marker survives across map loads. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	bool bPersistent = false;

	/** Additional gameplay tags for filtering. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	FGameplayTagContainer CustomTags;

	/** If true, automatically register with UWMapSubsystem on BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Map|Marker")
	bool bAutoRegister = true;

	// ========== Runtime ==========

	/** The MarkerID assigned by the subsystem after registration. Invalid if not registered. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Map|Marker")
	FGuid MarkerID;

	/** Build an FUWMapMarker from the component's current properties. */
	UFUNCTION(BlueprintPure, Category = "UW Map|Marker")
	FUWMapMarker GetMarkerData() const;

	/** Manually register this component's marker with the subsystem. No-op if already registered. */
	UFUNCTION(BlueprintCallable, Category = "UW Map|Marker")
	void RegisterMarker();

	/** Manually unregister this component's marker from the subsystem. No-op if not registered. */
	UFUNCTION(BlueprintCallable, Category = "UW Map|Marker")
	void UnregisterMarker();

	/** Returns true if this component currently has a registered marker. */
	UFUNCTION(BlueprintPure, Category = "UW Map|Marker")
	bool IsRegistered() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Whether the marker is currently registered with the subsystem. */
	bool bIsRegistered = false;
};
