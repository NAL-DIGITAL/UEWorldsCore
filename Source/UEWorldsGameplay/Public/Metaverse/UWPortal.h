// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "UWPortal.generated.h"

UENUM(BlueprintType)
enum class EUWPortalType : uint8
{
	/** Travel to another level */
	LevelTravel,
	/** Travel to another server */
	ServerTravel,
	/** Travel to instanced zone */
	InstanceTravel,
	/** Open external URL/world */
	ExternalLink
};

UENUM(BlueprintType)
enum class EUWPortalState : uint8
{
	Inactive,
	Activating,
	Active,
	Deactivating,
	Locked
};

USTRUCT(BlueprintType)
struct FUWPortalDestination
{
	GENERATED_BODY()

	/** Level to travel to (for LevelTravel) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSoftObjectPtr<UWorld> TargetLevel;

	/** Server address (for ServerTravel) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ServerAddress;

	/** Instance ID (for InstanceTravel) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString InstanceID;

	/** External URL (for ExternalLink) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ExternalURL;

	/** Spawn point name at destination */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName SpawnPointTag;

	/** Display name for the destination */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FText DisplayName;

	/** Description of destination */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FText Description;

	/** Preview image */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSoftObjectPtr<UTexture2D> PreviewImage;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPortalStateChangedDelegate, AUWPortal*, Portal, EUWPortalState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWPortalTravelDelegate, AUWPortal*, Portal, AActor*, Traveler, const FUWPortalDestination&, Destination);

/**
 * UWPortal - World/Level travel portal for metaverse.
 * Supports level streaming, server travel, instanced zones, and external links.
 * Provides visual preview of destination and travel confirmations.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWPortal : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWPortal();

	// ========== Components ==========

	/** Network optimization component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	/** Portal frame mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PortalFrame;

	/** Portal surface (for effects/render target) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PortalSurface;

	/** Portal trigger volume */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class UBoxComponent> PortalTrigger;

	// ========== Portal Settings ==========

	/** Type of portal */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Portal|Settings")
	EUWPortalType PortalType = EUWPortalType::LevelTravel;

	/** Destination configuration */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Portal|Settings")
	FUWPortalDestination Destination;

	/** If true, shows destination preview on portal surface */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Portal|Settings")
	bool bShowPreview = true;

	/** If true, requires confirmation before travel */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Portal|Settings")
	bool bRequireConfirmation = true;

	/** If true, travel happens on overlap */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Portal|Settings")
	bool bTravelOnOverlap = false;

	// ========== Requirements ==========

	/** Minimum player level to use portal */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Portal|Requirements", meta = (ClampMin = "0"))
	int32 RequiredLevel = 0;

	/** Required quest to complete */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Portal|Requirements")
	FName RequiredQuestID;

	/** Required item to possess */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Portal|Requirements")
	FName RequiredItemID;

	/** Required tags */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Portal|Requirements")
	FGameplayTagContainer RequiredTags;

	// ========== Visual Settings ==========

	/** Portal activation time */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Portal|Visual", meta = (ClampMin = "0.0"))
	float ActivationTime = 1.0f;

	/** Portal effect color */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Portal|Visual")
	FLinearColor PortalColor = FLinearColor(0.0f, 0.5f, 1.0f, 1.0f);

	/** Particle effect when active */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Portal|Visual")
	TObjectPtr<class UNiagaraSystem> ActiveEffect;

	/** Particle effect when traveling */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Portal|Visual")
	TObjectPtr<class UNiagaraSystem> TravelEffect;

	// ========== State ==========

	/** Current portal state */
	UPROPERTY(BlueprintReadOnly, Category = "UW Portal|State", ReplicatedUsing = OnRep_PortalState)
	EUWPortalState PortalState = EUWPortalState::Inactive;

	/** Number of travelers currently at portal */
	UFUNCTION(BlueprintPure, Category = "UW Portal|State")
	int32 GetTravelerCount() const { return TravelersAtPortal.Num(); }

	/** Check if actor meets requirements */
	UFUNCTION(BlueprintPure, Category = "UW Portal|State")
	bool MeetsRequirements(AActor* Actor) const;

	// ========== Events ==========

	/** Called when portal state changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Portal|Events")
	FUWPortalStateChangedDelegate OnPortalStateChanged;

	/** Called when travel begins */
	UPROPERTY(BlueprintAssignable, Category = "UW Portal|Events")
	FUWPortalTravelDelegate OnTravelBegin;

	/** Called when travel completes */
	UPROPERTY(BlueprintAssignable, Category = "UW Portal|Events")
	FUWPortalTravelDelegate OnTravelComplete;

	// ========== Control ==========

	/** Activate the portal */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|Control")
	void ActivatePortal();

	/** Deactivate the portal */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|Control")
	void DeactivatePortal();

	/** Lock the portal */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|Control")
	void LockPortal();

	/** Unlock the portal */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|Control")
	void UnlockPortal();

	/** Initiate travel for actor */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|Control")
	bool Travel(AActor* Traveler);

	/** Get destination info */
	UFUNCTION(BlueprintPure, Category = "UW Portal|Control")
	FUWPortalDestination GetDestination() const { return Destination; }

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event for portal activated */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Portal|Events", meta = (DisplayName = "On Portal Activated"))
	void K2_OnPortalActivated();

	/** Blueprint event before travel */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Portal|Events", meta = (DisplayName = "On Pre Travel"))
	bool K2_OnPreTravel(AActor* Traveler);

	/** Custom travel implementation (for Blueprint override) */
	UFUNCTION(BlueprintNativeEvent, Category = "UW Portal|Events", meta = (DisplayName = "Execute Travel"))
	void ExecuteTravel(AActor* Traveler);

	/** Called when PortalState is replicated */
	UFUNCTION()
	void OnRep_PortalState();

	/** Handle overlap */
	UFUNCTION()
	void OnPortalOverlapBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnPortalOverlapEnd(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

private:
	/** Actors currently at portal */
	TArray<TWeakObjectPtr<AActor>> TravelersAtPortal;

	/** Activation progress */
	float ActivationProgress = 0.0f;

	/** Set portal state */
	void SetPortalState(EUWPortalState NewState);

	/** Update portal visuals */
	void UpdatePortalVisuals();

	/** Execute level travel */
	void ExecuteLevelTravel(AActor* Traveler);

	/** Execute server travel */
	void ExecuteServerTravel(AActor* Traveler);

	/** Execute instance travel */
	void ExecuteInstanceTravel(AActor* Traveler);

	/** Execute external link */
	void ExecuteExternalLink(AActor* Traveler);
};
