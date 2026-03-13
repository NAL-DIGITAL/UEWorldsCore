// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWWorldGate.generated.h"

UENUM(BlueprintType)
enum class EUWWorldStatus : uint8
{
	Unknown,
	Online,
	Offline,
	Maintenance,
	Full,
	Private
};

USTRUCT(BlueprintType)
struct FUWWorldInfo
{
	GENERATED_BODY()

	/** Unique world identifier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString WorldID;

	/** Display name */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FText WorldName;

	/** Description */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FText Description;

	/** World creator/owner */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString OwnerID;

	/** Current player count */
	UPROPERTY(BlueprintReadOnly)
	int32 PlayerCount = 0;

	/** Maximum players */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 MaxPlayers = 100;

	/** World status */
	UPROPERTY(BlueprintReadOnly)
	EUWWorldStatus Status = EUWWorldStatus::Unknown;

	/** World tags (for search/filter) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FString> Tags;

	/** Preview image URL or asset */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString PreviewImageURL;

	/** World version */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Version;

	/** Is this a featured world */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bFeatured = false;

	/** Minimum required level */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 RequiredLevel = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWWorldGateInfoDelegate, AUWWorldGate*, Gate, const FUWWorldInfo&, WorldInfo);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWWorldGateTravelDelegate, AUWWorldGate*, Gate, AActor*, Traveler, const FString&, WorldID);

/**
 * UWWorldGate - Metaverse world connection point.
 * Handles connections to other user-created worlds, instances, and servers.
 * Provides world info display, friend locations, and seamless travel.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWWorldGate : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWWorldGate();

	// ========== Components ==========

	/** Gate structure mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> GateMesh;

	/** Info display point */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> InfoDisplayPoint;

	/** Interaction trigger */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class USphereComponent> InteractionTrigger;

	// ========== World Settings ==========

	/** Target world info (for static gates) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW WorldGate|World")
	FUWWorldInfo TargetWorld;

	/** If true, world is fetched dynamically from service */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW WorldGate|World")
	bool bDynamicWorld = false;

	/** World ID to fetch (for dynamic worlds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW WorldGate|World", meta = (EditCondition = "bDynamicWorld"))
	FString DynamicWorldID;

	/** If true, shows random featured world */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW WorldGate|World")
	bool bShowFeaturedWorld = false;

	// ========== Display Settings ==========

	/** If true, displays world info hologram */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW WorldGate|Display")
	bool bShowWorldInfo = true;

	/** If true, shows player count */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW WorldGate|Display")
	bool bShowPlayerCount = true;

	/** If true, shows friends in world */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW WorldGate|Display")
	bool bShowFriends = true;

	/** Info refresh interval */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW WorldGate|Display", meta = (ClampMin = "1.0"))
	float RefreshInterval = 30.0f;

	// ========== Travel Settings ==========

	/** If true, shows confirmation dialog */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW WorldGate|Travel")
	bool bRequireConfirmation = true;

	/** If true, saves player state before travel */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW WorldGate|Travel")
	bool bSaveStateOnTravel = true;

	/** Party travel mode */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW WorldGate|Travel")
	bool bAllowPartyTravel = true;

	// ========== State ==========

	/** Get current world info */
	UFUNCTION(BlueprintPure, Category = "UW WorldGate|State")
	FUWWorldInfo GetWorldInfo() const { return CachedWorldInfo; }

	/** Is world available */
	UFUNCTION(BlueprintPure, Category = "UW WorldGate|State")
	bool IsWorldAvailable() const;

	/** Get world status */
	UFUNCTION(BlueprintPure, Category = "UW WorldGate|State")
	EUWWorldStatus GetWorldStatus() const { return CachedWorldInfo.Status; }

	// ========== Events ==========

	/** Called when world info is updated */
	UPROPERTY(BlueprintAssignable, Category = "UW WorldGate|Events")
	FUWWorldGateInfoDelegate OnWorldInfoUpdated;

	/** Called when travel begins */
	UPROPERTY(BlueprintAssignable, Category = "UW WorldGate|Events")
	FUWWorldGateTravelDelegate OnTravelBegin;

	/** Called when travel fails */
	UPROPERTY(BlueprintAssignable, Category = "UW WorldGate|Events")
	FUWWorldGateTravelDelegate OnTravelFailed;

	// ========== Control ==========

	/** Refresh world info from service */
	UFUNCTION(BlueprintCallable, Category = "UW WorldGate|Control")
	void RefreshWorldInfo();

	/** Travel to the world */
	UFUNCTION(BlueprintCallable, Category = "UW WorldGate|Control")
	bool TravelToWorld(AActor* Traveler);

	/** Travel with party */
	UFUNCTION(BlueprintCallable, Category = "UW WorldGate|Control")
	bool TravelWithParty(AActor* PartyLeader);

	/** Set target world */
	UFUNCTION(BlueprintCallable, Category = "UW WorldGate|Control")
	void SetTargetWorld(const FUWWorldInfo& NewWorld);

	/** Check if actor can travel */
	UFUNCTION(BlueprintPure, Category = "UW WorldGate|Control")
	bool CanTravel(AActor* Traveler) const;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Blueprint event for world info received */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW WorldGate|Events", meta = (DisplayName = "On World Info Received"))
	void K2_OnWorldInfoReceived(const FUWWorldInfo& WorldInfo);

	/** Blueprint event before travel */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW WorldGate|Events", meta = (DisplayName = "On Pre Travel"))
	bool K2_OnPreTravel(AActor* Traveler);

	/** Custom travel implementation */
	UFUNCTION(BlueprintNativeEvent, Category = "UW WorldGate|Events", meta = (DisplayName = "Execute World Travel"))
	void ExecuteWorldTravel(AActor* Traveler, const FString& WorldID);

	/** Fetch world info from service */
	UFUNCTION(BlueprintNativeEvent, Category = "UW WorldGate|Events", meta = (DisplayName = "Fetch World Info"))
	void FetchWorldInfo(const FString& WorldID);

private:
	/** Cached world info */
	FUWWorldInfo CachedWorldInfo;

	/** Time since last refresh */
	float TimeSinceRefresh = 0.0f;

	/** Is currently fetching info */
	bool bIsFetching = false;

	/** Update display based on world info */
	void UpdateDisplay();

	/** Handle world info received from service */
	void OnWorldInfoReceived(const FUWWorldInfo& WorldInfo);
};
