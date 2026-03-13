// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWNameplateTypes.h"
#include "UWNameplateComponent.generated.h"

class UWidgetComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNameplateDataChanged, const FUWNameplateData&, NewData);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNameplateVisibilityChanged, bool, bIsVisible);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPlayerStatusChanged, EUWPlayerStatus, NewStatus);

/**
 * Nameplate component - displays player information above character
 * Similar to VRChat/RecRoom nameplate system
 */
UCLASS(ClassGroup = (UWorlds), meta = (BlueprintSpawnableComponent))
class UEWORLDSGAMEPLAY_API UUWNameplateComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWNameplateComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// --- Data Management ---

	// Set nameplate data
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void SetNameplateData(const FUWNameplateData& Data);

	// Get nameplate data
	UFUNCTION(BlueprintPure, Category = "Nameplate")
	FUWNameplateData GetNameplateData() const { return NameplateData; }

	// Update display name
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void SetDisplayName(const FString& NewName);

	// Update player status
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void SetPlayerStatus(EUWPlayerStatus NewStatus, const FString& CustomText = TEXT(""));

	// Set custom status text
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void SetCustomStatus(const FString& StatusText);

	// Update trust rank
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void SetTrustRank(const FString& RankName, FLinearColor RankColor);

	// --- Icons ---

	// Add icon to nameplate
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void AddIcon(EUWNameplateIcon Icon);

	// Remove icon from nameplate
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void RemoveIcon(EUWNameplateIcon Icon);

	// Clear all icons
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void ClearIcons();

	// Check if icon is displayed
	UFUNCTION(BlueprintPure, Category = "Nameplate")
	bool HasIcon(EUWNameplateIcon Icon) const;

	// --- Badges ---

	// Add badge
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void AddBadge(const FUWNameplateBadge& Badge);

	// Remove badge by ID
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void RemoveBadge(FName BadgeID);

	// Clear all badges
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void ClearBadges();

	// --- Voice ---

	// Update speaking state
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void SetSpeaking(bool bSpeaking, float Level = 0.0f);

	// --- Style ---

	// Set nameplate style
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void SetStyle(const FUWNameplateStyle& NewStyle);

	// Get nameplate style
	UFUNCTION(BlueprintPure, Category = "Nameplate")
	FUWNameplateStyle GetStyle() const { return NameplateData.Style; }

	// --- Visibility ---

	// Show nameplate
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void ShowNameplate();

	// Hide nameplate
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void HideNameplate();

	// Set visibility mode
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void SetVisibilityMode(EUWNameplateVisibility Mode);

	// Is nameplate currently visible
	UFUNCTION(BlueprintPure, Category = "Nameplate")
	bool IsNameplateVisible() const { return bIsVisible; }

	// Force visibility state (ignores visibility mode)
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void SetForcedVisibility(bool bVisible, bool bForce);

	// --- Flags ---

	// Set friend status
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void SetFriend(bool bIsFriend);

	// Set party status
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void SetInParty(bool bInParty);

	// Set blocked status (hides nameplate if true)
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void SetBlocked(bool bBlocked);

	// --- Configuration ---

	// Get local player's nameplate settings
	UFUNCTION(BlueprintPure, Category = "Nameplate")
	static FUWNameplateSettings GetLocalNameplateSettings();

	// Apply settings from local player
	UFUNCTION(BlueprintCallable, Category = "Nameplate")
	void ApplyLocalSettings();

	// --- Widget Access ---

	// Get the widget component
	UFUNCTION(BlueprintPure, Category = "Nameplate")
	UWidgetComponent* GetWidgetComponent() const { return WidgetComponent; }

	// Get nameplate widget (if using UMG)
	UFUNCTION(BlueprintPure, Category = "Nameplate")
	UUserWidget* GetNameplateWidget() const;

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "Nameplate|Events")
	FOnNameplateDataChanged OnNameplateDataChanged;

	UPROPERTY(BlueprintAssignable, Category = "Nameplate|Events")
	FOnNameplateVisibilityChanged OnNameplateVisibilityChanged;

	UPROPERTY(BlueprintAssignable, Category = "Nameplate|Events")
	FOnPlayerStatusChanged OnPlayerStatusChanged;

protected:
	// Widget class to use for nameplate
	UPROPERTY(EditAnywhere, Category = "Nameplate")
	TSubclassOf<UUserWidget> NameplateWidgetClass;

	// Height offset from owner's root
	UPROPERTY(EditAnywhere, Category = "Nameplate")
	float HeightOffset = 200.0f;

	// Should billboard (face camera)
	UPROPERTY(EditAnywhere, Category = "Nameplate")
	bool bBillboard = true;

	// Current visibility mode
	UPROPERTY(EditAnywhere, Category = "Nameplate")
	EUWNameplateVisibility VisibilityMode = EUWNameplateVisibility::Always;

	// Base scale
	UPROPERTY(EditAnywhere, Category = "Nameplate")
	float BaseScale = 1.0f;

	// Nameplate data
	UPROPERTY(Replicated)
	FUWNameplateData NameplateData;

	// Widget component
	UPROPERTY()
	UWidgetComponent* WidgetComponent;

	// Current visibility state
	bool bIsVisible = true;

	// Forced visibility
	bool bForcedVisibility = false;
	bool bForceState = false;

	// Time since looked at (for LookAt visibility mode)
	float TimeSinceLookedAt = 0.0f;

	// Distance to local player (cached)
	float DistanceToLocalPlayer = 0.0f;

	// Is local player looking at this nameplate
	bool bIsBeingLookedAt = false;

	// Create widget component
	void CreateWidgetComponent();

	// Update widget with current data
	void UpdateWidget();

	// Update visibility based on mode and distance
	void UpdateVisibility();

	// Update scale based on distance
	void UpdateScale();

	// Calculate current display mode based on distance
	EUWNameplateDisplayMode GetCurrentDisplayMode() const;

	// Calculate opacity based on distance
	float GetDistanceOpacity() const;

	// Check if local player is looking at this nameplate
	bool CheckLookAt() const;

	// Replication
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Called when data is replicated
	UFUNCTION()
	void OnRep_NameplateData();
};
