// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Moderation/UWModerationTypes.h"
#include "UWPersonalSpaceComponent.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

// Personal space mode
UENUM(BlueprintType)
enum class EUWPersonalSpaceMode : uint8
{
	Disabled,       // No personal space
	Soft,           // Visual indicator only
	Push,           // Gently pushes others away
	Block,          // Hard collision barrier
	Hide            // Hides/fades players inside
};

// Who is affected by personal space
UENUM(BlueprintType)
enum class EUWPersonalSpaceTarget : uint8
{
	Everyone,
	StrangersOnly,  // Not friends
	NonTrusted,     // Below certain trust level
	Custom          // Custom list
};

// Personal space settings
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWPersonalSpaceSettings
{
	GENERATED_BODY()

	// Is personal space enabled
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PersonalSpace")
	bool bEnabled = true;

	// Personal space mode
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PersonalSpace")
	EUWPersonalSpaceMode Mode = EUWPersonalSpaceMode::Hide;

	// Who is affected
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PersonalSpace")
	EUWPersonalSpaceTarget Target = EUWPersonalSpaceTarget::StrangersOnly;

	// Personal space radius (cm)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PersonalSpace", meta = (ClampMin = "10", ClampMax = "500"))
	float Radius = 75.0f;

	// Minimum trust rank not affected (if Target == NonTrusted)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PersonalSpace")
	EUWTrustRank MinTrustRank = EUWTrustRank::Known;

	// Show visual indicator
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PersonalSpace")
	bool bShowVisualIndicator = true;

	// Visual indicator color
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PersonalSpace")
	FLinearColor IndicatorColor = FLinearColor(0.2f, 0.5f, 1.0f, 0.3f);

	// Activation delay (seconds) - avoids accidental activation
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PersonalSpace", meta = (ClampMin = "0", ClampMax = "2"))
	float ActivationDelay = 0.2f;

	// Play sound when activated
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PersonalSpace")
	bool bPlayActivationSound = true;

	// Haptic feedback when activated (VR)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PersonalSpace")
	bool bHapticFeedback = true;

	// Also hide voice from affected players
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PersonalSpace")
	bool bMuteVoice = false;

	// Also hide nameplates of affected players
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PersonalSpace")
	bool bHideNameplates = false;

	// Exceptions (player IDs that bypass personal space)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PersonalSpace")
	TArray<FString> ExceptPlayerIDs;
};

// Info about a player in personal space
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWPersonalSpaceViolation
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "PersonalSpace")
	FString PlayerID;

	UPROPERTY(BlueprintReadOnly, Category = "PersonalSpace")
	float Distance = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "PersonalSpace")
	float TimeInside = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "PersonalSpace")
	bool bIsBlocked = false;

	UPROPERTY(BlueprintReadOnly, Category = "PersonalSpace")
	AActor* PlayerActor = nullptr;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPersonalSpaceEntered, const FUWPersonalSpaceViolation&, Violation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPersonalSpaceExited, const FString&, PlayerID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPersonalSpaceBlocked, const FUWPersonalSpaceViolation&, Violation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPersonalSpaceModeChanged, EUWPersonalSpaceMode, NewMode);

/**
 * UWPersonalSpaceComponent - Personal space / shield bubble for player safety
 * Similar to VRChat's personal space feature
 */
UCLASS(ClassGroup = (UWorlds), meta = (BlueprintSpawnableComponent))
class UEWORLDSGAMEPLAY_API UUWPersonalSpaceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWPersonalSpaceComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// --- Control ---

	// Enable personal space
	UFUNCTION(BlueprintCallable, Category = "PersonalSpace")
	void EnablePersonalSpace();

	// Disable personal space
	UFUNCTION(BlueprintCallable, Category = "PersonalSpace")
	void DisablePersonalSpace();

	// Toggle personal space
	UFUNCTION(BlueprintCallable, Category = "PersonalSpace")
	void TogglePersonalSpace();

	// Is personal space active
	UFUNCTION(BlueprintPure, Category = "PersonalSpace")
	bool IsPersonalSpaceActive() const { return bIsActive; }

	// --- Settings ---

	// Get settings
	UFUNCTION(BlueprintPure, Category = "PersonalSpace")
	FUWPersonalSpaceSettings GetSettings() const { return Settings; }

	// Set settings
	UFUNCTION(BlueprintCallable, Category = "PersonalSpace")
	void SetSettings(const FUWPersonalSpaceSettings& NewSettings);

	// Set mode
	UFUNCTION(BlueprintCallable, Category = "PersonalSpace")
	void SetMode(EUWPersonalSpaceMode NewMode);

	// Set radius
	UFUNCTION(BlueprintCallable, Category = "PersonalSpace")
	void SetRadius(float NewRadius);

	// --- Exceptions ---

	// Add exception (player who bypasses personal space)
	UFUNCTION(BlueprintCallable, Category = "PersonalSpace")
	void AddException(const FString& PlayerID);

	// Remove exception
	UFUNCTION(BlueprintCallable, Category = "PersonalSpace")
	void RemoveException(const FString& PlayerID);

	// Clear all exceptions
	UFUNCTION(BlueprintCallable, Category = "PersonalSpace")
	void ClearExceptions();

	// Is player excepted
	UFUNCTION(BlueprintPure, Category = "PersonalSpace")
	bool IsPlayerExcepted(const FString& PlayerID) const;

	// --- Query ---

	// Get players currently in personal space
	UFUNCTION(BlueprintPure, Category = "PersonalSpace")
	TArray<FUWPersonalSpaceViolation> GetPlayersInPersonalSpace() const;

	// Get number of players in personal space
	UFUNCTION(BlueprintPure, Category = "PersonalSpace")
	int32 GetViolationCount() const { return CurrentViolations.Num(); }

	// Is any player in personal space
	UFUNCTION(BlueprintPure, Category = "PersonalSpace")
	bool HasViolations() const { return CurrentViolations.Num() > 0; }

	// Check if specific player is in personal space
	UFUNCTION(BlueprintPure, Category = "PersonalSpace")
	bool IsPlayerInPersonalSpace(const FString& PlayerID) const;

	// --- Quick Shield (panic button) ---

	// Activate quick shield (instant max protection)
	UFUNCTION(BlueprintCallable, Category = "PersonalSpace")
	void ActivateQuickShield(float Duration = 5.0f);

	// Deactivate quick shield
	UFUNCTION(BlueprintCallable, Category = "PersonalSpace")
	void DeactivateQuickShield();

	// Is quick shield active
	UFUNCTION(BlueprintPure, Category = "PersonalSpace")
	bool IsQuickShieldActive() const { return bQuickShieldActive; }

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "PersonalSpace|Events")
	FOnPersonalSpaceEntered OnPersonalSpaceEntered;

	UPROPERTY(BlueprintAssignable, Category = "PersonalSpace|Events")
	FOnPersonalSpaceExited OnPersonalSpaceExited;

	UPROPERTY(BlueprintAssignable, Category = "PersonalSpace|Events")
	FOnPersonalSpaceBlocked OnPersonalSpaceBlocked;

	UPROPERTY(BlueprintAssignable, Category = "PersonalSpace|Events")
	FOnPersonalSpaceModeChanged OnPersonalSpaceModeChanged;

protected:
	// Settings
	UPROPERTY(EditAnywhere, Category = "PersonalSpace")
	FUWPersonalSpaceSettings Settings;

	// Is currently active
	bool bIsActive = false;

	// Quick shield state
	bool bQuickShieldActive = false;
	float QuickShieldTimeRemaining = 0.0f;
	FUWPersonalSpaceSettings SavedSettings; // Settings before quick shield

	// Current violations
	UPROPERTY()
	TMap<FString, FUWPersonalSpaceViolation> CurrentViolations;

	// Trigger sphere
	UPROPERTY()
	USphereComponent* TriggerSphere;

	// Visual indicator mesh
	UPROPERTY()
	UStaticMeshComponent* IndicatorMesh;

	// Dynamic material for indicator
	UPROPERTY()
	UMaterialInstanceDynamic* IndicatorMaterial;

	// Create visual components
	void CreateVisualComponents();

	// Update visual indicator
	void UpdateVisualIndicator();

	// Update violations
	void UpdateViolations(float DeltaTime);

	// Check if player should be affected
	bool ShouldAffectPlayer(AActor* PlayerActor, const FString& PlayerID) const;

	// Apply effect to player
	void ApplyEffect(AActor* PlayerActor, const FUWPersonalSpaceViolation& Violation);

	// Remove effect from player
	void RemoveEffect(AActor* PlayerActor, const FString& PlayerID);

	// Get player ID from actor
	FString GetPlayerIDFromActor(AActor* Actor) const;

	// Is player a friend
	bool IsPlayerFriend(const FString& PlayerID) const;

	// Get player trust rank
	EUWTrustRank GetPlayerTrustRank(const FString& PlayerID) const;

	// Trigger overlap callbacks
	UFUNCTION()
	void OnTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnTriggerEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);
};
