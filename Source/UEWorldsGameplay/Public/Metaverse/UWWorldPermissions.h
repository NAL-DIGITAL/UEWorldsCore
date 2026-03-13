// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWWorldPermissions.generated.h"

class APlayerController;
class APlayerState;

// Permission level for world features
UENUM(BlueprintType)
enum class EUWPermissionLevel : uint8
{
	Disabled,       // Feature disabled for all
	OwnerOnly,      // Only world owner
	Moderators,     // Owner + moderators
	Trusted,        // Trusted users and above
	Friends,        // Friends of owner
	Everyone        // All users
};

// Individual world permissions
UENUM(BlueprintType)
enum class EUWWorldPermission : uint8
{
	// Movement & Interaction
	CanFly,
	CanTeleport,
	CanClimb,
	CanSwim,
	CanUseVehicles,
	CanPickupObjects,
	CanUseTools,

	// Avatar
	CanUseCustomAvatars,
	CanUseAvatarParticles,
	CanUseShaders,
	CanPlayEmotes,
	CanUseProps,

	// Social
	CanSpeak,
	CanUseChat,
	CanInvitePlayers,
	CanDrawPens,
	CanSpawnObjects,

	// Creation (RecRoom-like)
	CanBuild,
	CanModifyWorld,
	CanPlaceGadgets,
	CanScript,

	// Content
	CanPlayAudio,
	CanPlayVideo,
	CanStreamMedia,

	// Admin
	CanKickPlayers,
	CanBanPlayers,
	CanMutePlayers,
	CanModerateContent,

	Max UMETA(Hidden)
};

// World permission configuration
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWWorldPermissionConfig
{
	GENERATED_BODY()

	// Default permission level for this permission
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Permissions")
	EUWPermissionLevel DefaultLevel = EUWPermissionLevel::Everyone;

	// Minimum trust rank required (overrides level if higher)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Permissions")
	FName MinimumTrustRank;

	// Game passes that grant this permission
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Permissions")
	TArray<FString> GamePassOverrides;

	// Tags that grant this permission
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Permissions")
	FGameplayTagContainer GrantingTags;

	// Is this permission locked (can't be changed by world owner)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Permissions")
	bool bLocked = false;
};

// World safety/content settings
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWWorldSafetySettings
{
	GENERATED_BODY()

	// --- Content Ratings ---

	// Age restriction
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Safety")
	bool bAgeRestricted = false;

	// Allow custom avatars
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Safety")
	bool bAllowCustomAvatars = true;

	// Maximum avatar triangle count (0 = unlimited)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Safety", meta = (ClampMin = "0"))
	int32 MaxAvatarTriangles = 0;

	// Maximum avatar texture memory MB (0 = unlimited)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Safety", meta = (ClampMin = "0"))
	int32 MaxAvatarTextureMB = 0;

	// Block avatars below trust rank
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Safety")
	FName MinAvatarTrustRank;

	// --- Performance ---

	// Maximum particles per player
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Safety", meta = (ClampMin = "0"))
	int32 MaxParticlesPerPlayer = 1000;

	// Maximum audio sources per player
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Safety", meta = (ClampMin = "0"))
	int32 MaxAudioSourcesPerPlayer = 5;

	// Maximum lights per player
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Safety", meta = (ClampMin = "0"))
	int32 MaxLightsPerPlayer = 3;

	// --- Safety ---

	// Personal space bubble size (cm, 0 = disabled)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Safety", meta = (ClampMin = "0"))
	float PersonalSpaceRadius = 50.0f;

	// Auto-hide avatars when crowded
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Safety")
	bool bAutoHideCrowded = true;

	// Player count threshold for auto-hide
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Safety", meta = (ClampMin = "5"))
	int32 CrowdedThreshold = 20;

	// Enable anti-crash protection
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Safety")
	bool bAntiCrashProtection = true;

	// --- Moderation ---

	// Auto-moderation enabled
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Safety")
	bool bAutoModeration = true;

	// Chat filter enabled
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Safety")
	bool bChatFilter = true;

	// Report abuse enabled
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Safety")
	bool bReportingEnabled = true;
};

// Player role in world
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWWorldPlayerRole
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Permissions")
	FName RoleName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Permissions")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Permissions")
	FLinearColor RoleColor = FLinearColor::White;

	// Permission overrides for this role
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Permissions")
	TMap<EUWWorldPermission, bool> PermissionOverrides;

	// Priority (higher = more important, used for conflicts)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Permissions")
	int32 Priority = 0;

	// Can this role manage players with lower priority roles
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Permissions")
	bool bCanManageLowerRoles = false;
};

// Player permission data in current world
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWPlayerWorldPermissions
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Permissions")
	FString PlayerID;

	// Assigned roles
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Permissions")
	TArray<FName> Roles;

	// Individual permission overrides (takes precedence over roles)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Permissions")
	TMap<EUWWorldPermission, bool> IndividualOverrides;

	// Temporary mute until
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Permissions")
	FDateTime MutedUntil;

	// Is banned from this world
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Permissions")
	bool bBanned = false;

	// Ban reason
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Permissions")
	FString BanReason;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPermissionChanged, const FString&, PlayerID, EUWWorldPermission, Permission);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRoleAssigned, const FString&, PlayerID, FName, RoleName);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPlayerKicked, const FString&, PlayerID, const FString&, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPlayerBanned, const FString&, PlayerID, const FString&, Reason);

/**
 * UWWorldPermissions - World subsystem for managing player permissions
 * Similar to VRChat world permissions and RecRoom room moderator system
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWWorldPermissions : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	// --- Permission Checking ---

	// Check if player has permission
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	bool HasPermission(const FString& PlayerID, EUWWorldPermission Permission) const;

	// Check if local player has permission
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	bool LocalPlayerHasPermission(EUWWorldPermission Permission) const;

	// Check if player can perform action on another player
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	bool CanModeratePlayer(const FString& ModeratorID, const FString& TargetID) const;

	// Get effective permission level for player
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	EUWPermissionLevel GetEffectivePermissionLevel(const FString& PlayerID, EUWWorldPermission Permission) const;

	// --- Permission Configuration ---

	// Set permission configuration
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	void SetPermissionConfig(EUWWorldPermission Permission, const FUWWorldPermissionConfig& Config);

	// Get permission configuration
	UFUNCTION(BlueprintPure, Category = "Permissions")
	FUWWorldPermissionConfig GetPermissionConfig(EUWWorldPermission Permission) const;

	// Set default permission level
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	void SetDefaultPermissionLevel(EUWWorldPermission Permission, EUWPermissionLevel Level);

	// --- Safety Settings ---

	// Get world safety settings
	UFUNCTION(BlueprintPure, Category = "Permissions")
	FUWWorldSafetySettings GetSafetySettings() const { return SafetySettings; }

	// Set world safety settings
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	void SetSafetySettings(const FUWWorldSafetySettings& Settings);

	// --- Roles ---

	// Register role
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	void RegisterRole(const FUWWorldPlayerRole& Role);

	// Remove role
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	void UnregisterRole(FName RoleName);

	// Get all roles
	UFUNCTION(BlueprintPure, Category = "Permissions")
	TArray<FUWWorldPlayerRole> GetAllRoles() const;

	// Get role by name
	UFUNCTION(BlueprintPure, Category = "Permissions")
	bool GetRole(FName RoleName, FUWWorldPlayerRole& OutRole) const;

	// Assign role to player
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	bool AssignRole(const FString& PlayerID, FName RoleName);

	// Remove role from player
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	bool RemoveRole(const FString& PlayerID, FName RoleName);

	// Get player's roles
	UFUNCTION(BlueprintPure, Category = "Permissions")
	TArray<FName> GetPlayerRoles(const FString& PlayerID) const;

	// Check if player has role
	UFUNCTION(BlueprintPure, Category = "Permissions")
	bool HasRole(const FString& PlayerID, FName RoleName) const;

	// Get highest priority role for player
	UFUNCTION(BlueprintPure, Category = "Permissions")
	FName GetHighestRole(const FString& PlayerID) const;

	// --- Individual Permissions ---

	// Grant permission to specific player
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	void GrantPermission(const FString& PlayerID, EUWWorldPermission Permission);

	// Revoke permission from specific player
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	void RevokePermission(const FString& PlayerID, EUWWorldPermission Permission);

	// Clear permission override for player (fall back to role/default)
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	void ClearPermissionOverride(const FString& PlayerID, EUWWorldPermission Permission);

	// --- Moderation Actions ---

	// Mute player
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	bool MutePlayer(const FString& PlayerID, int32 DurationMinutes = 0, const FString& Reason = TEXT(""));

	// Unmute player
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	bool UnmutePlayer(const FString& PlayerID);

	// Is player muted
	UFUNCTION(BlueprintPure, Category = "Permissions")
	bool IsPlayerMuted(const FString& PlayerID) const;

	// Kick player from world
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	bool KickPlayer(const FString& PlayerID, const FString& Reason = TEXT(""));

	// Ban player from world
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	bool BanPlayer(const FString& PlayerID, const FString& Reason = TEXT(""));

	// Unban player
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	bool UnbanPlayer(const FString& PlayerID);

	// Is player banned
	UFUNCTION(BlueprintPure, Category = "Permissions")
	bool IsPlayerBanned(const FString& PlayerID) const;

	// Get banned players
	UFUNCTION(BlueprintPure, Category = "Permissions")
	TArray<FString> GetBannedPlayers() const;

	// --- Owner/Moderator Queries ---

	// Is player the world owner
	UFUNCTION(BlueprintPure, Category = "Permissions")
	bool IsWorldOwner(const FString& PlayerID) const;

	// Is player a moderator
	UFUNCTION(BlueprintPure, Category = "Permissions")
	bool IsModerator(const FString& PlayerID) const;

	// Get world owner ID
	UFUNCTION(BlueprintPure, Category = "Permissions")
	FString GetWorldOwnerID() const { return WorldOwnerID; }

	// Set world owner (internal use)
	UFUNCTION(BlueprintCallable, Category = "Permissions")
	void SetWorldOwner(const FString& OwnerID);

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "Permissions|Events")
	FOnPermissionChanged OnPermissionChanged;

	UPROPERTY(BlueprintAssignable, Category = "Permissions|Events")
	FOnRoleAssigned OnRoleAssigned;

	UPROPERTY(BlueprintAssignable, Category = "Permissions|Events")
	FOnPlayerKicked OnPlayerKicked;

	UPROPERTY(BlueprintAssignable, Category = "Permissions|Events")
	FOnPlayerBanned OnPlayerBanned;

protected:
	// World owner player ID
	UPROPERTY()
	FString WorldOwnerID;

	// Permission configurations
	UPROPERTY()
	TMap<EUWWorldPermission, FUWWorldPermissionConfig> PermissionConfigs;

	// Safety settings
	UPROPERTY()
	FUWWorldSafetySettings SafetySettings;

	// Defined roles
	UPROPERTY()
	TMap<FName, FUWWorldPlayerRole> Roles;

	// Player permissions data
	UPROPERTY()
	TMap<FString, FUWPlayerWorldPermissions> PlayerPermissions;

	// Initialize default permissions
	void InitializeDefaultPermissions();

	// Initialize default roles
	void InitializeDefaultRoles();

	// Get or create player permissions
	FUWPlayerWorldPermissions& GetOrCreatePlayerPermissions(const FString& PlayerID);

	// Check player's trust rank
	bool MeetsTrustRequirement(const FString& PlayerID, FName RequiredRank) const;

	// Check if player has required game pass
	bool HasRequiredGamePass(const FString& PlayerID, const TArray<FString>& GamePasses) const;

	// Get local player ID
	FString GetLocalPlayerID() const;
};
