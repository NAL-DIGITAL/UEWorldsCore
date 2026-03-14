// Copyright NALWorlds Team. All Rights Reserved.

#include "Metaverse/UWWorldPermissions.h"
#include "Social/UWModerationSubsystem.h"
#include "Social/UWTrustTracker.h"
#include "Economy/UWEconomySubsystem.h"
#include "Social/UWSocialSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/World.h"

void UUWWorldPermissions::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	InitializeDefaultPermissions();
	InitializeDefaultRoles();
}

void UUWWorldPermissions::Deinitialize()
{
	Super::Deinitialize();
}

bool UUWWorldPermissions::HasPermission(const FString& PlayerID, EUWWorldPermission Permission) const
{
	// Owner always has all permissions
	if (IsWorldOwner(PlayerID))
	{
		return true;
	}

	// Check if banned
	if (IsPlayerBanned(PlayerID))
	{
		return false;
	}

	// Check individual overrides first
	const FUWPlayerWorldPermissions* PlayerPerms = PlayerPermissions.Find(PlayerID);
	if (PlayerPerms)
	{
		if (const bool* Override = PlayerPerms->IndividualOverrides.Find(Permission))
		{
			return *Override;
		}
	}

	// Check role permissions
	if (PlayerPerms)
	{
		for (const FName& RoleName : PlayerPerms->Roles)
		{
			if (const FUWWorldPlayerRole* Role = Roles.Find(RoleName))
			{
				if (const bool* RoleOverride = Role->PermissionOverrides.Find(Permission))
				{
					if (*RoleOverride)
					{
						return true;
					}
				}
			}
		}
	}

	// Check default permission config
	const FUWWorldPermissionConfig* Config = PermissionConfigs.Find(Permission);
	if (!Config)
	{
		return true; // Default to allowed if not configured
	}

	// Check trust rank requirement
	if (!Config->MinimumTrustRank.IsNone())
	{
		if (!MeetsTrustRequirement(PlayerID, Config->MinimumTrustRank))
		{
			return false;
		}
	}

	// Check game pass overrides
	if (Config->GamePassOverrides.Num() > 0)
	{
		if (HasRequiredGamePass(PlayerID, Config->GamePassOverrides))
		{
			return true;
		}
	}

	// Check permission level
	switch (Config->DefaultLevel)
	{
	case EUWPermissionLevel::Disabled:
		return false;

	case EUWPermissionLevel::OwnerOnly:
		return IsWorldOwner(PlayerID);

	case EUWPermissionLevel::Moderators:
		return IsModerator(PlayerID);

	case EUWPermissionLevel::Trusted:
		return MeetsTrustRequirement(PlayerID, FName("Trusted User"));

	case EUWPermissionLevel::Friends:
		{
			UGameInstance* GI = GetWorld()->GetGameInstance();
			if (GI)
			{
				if (UUWSocialSubsystem* Social = GI->GetSubsystem<UUWSocialSubsystem>())
				{
					// Check if friend of owner
					// For simplicity, using current player's friend status
					return Social->IsFriend(WorldOwnerID);
				}
			}
			return false;
		}

	case EUWPermissionLevel::Everyone:
		return true;

	default:
		return false;
	}
}

bool UUWWorldPermissions::LocalPlayerHasPermission(EUWWorldPermission Permission) const
{
	return HasPermission(GetLocalPlayerID(), Permission);
}

bool UUWWorldPermissions::CanModeratePlayer(const FString& ModeratorID, const FString& TargetID) const
{
	// Owner can moderate anyone
	if (IsWorldOwner(ModeratorID))
	{
		return true;
	}

	// Can't moderate owner
	if (IsWorldOwner(TargetID))
	{
		return false;
	}

	// Check role hierarchy
	FName ModeratorRole = GetHighestRole(ModeratorID);
	FName TargetRole = GetHighestRole(TargetID);

	const FUWWorldPlayerRole* ModRole = Roles.Find(ModeratorRole);
	const FUWWorldPlayerRole* TgtRole = Roles.Find(TargetRole);

	if (!ModRole)
	{
		return false;
	}

	if (!ModRole->bCanManageLowerRoles)
	{
		return false;
	}

	int32 ModPriority = ModRole->Priority;
	int32 TgtPriority = TgtRole ? TgtRole->Priority : 0;

	return ModPriority > TgtPriority;
}

EUWPermissionLevel UUWWorldPermissions::GetEffectivePermissionLevel(const FString& PlayerID, EUWWorldPermission Permission) const
{
	const FUWWorldPermissionConfig* Config = PermissionConfigs.Find(Permission);
	if (!Config)
	{
		return EUWPermissionLevel::Everyone;
	}

	return Config->DefaultLevel;
}

void UUWWorldPermissions::SetPermissionConfig(EUWWorldPermission Permission, const FUWWorldPermissionConfig& Config)
{
	PermissionConfigs.Add(Permission, Config);
}

FUWWorldPermissionConfig UUWWorldPermissions::GetPermissionConfig(EUWWorldPermission Permission) const
{
	if (const FUWWorldPermissionConfig* Config = PermissionConfigs.Find(Permission))
	{
		return *Config;
	}
	return FUWWorldPermissionConfig();
}

void UUWWorldPermissions::SetDefaultPermissionLevel(EUWWorldPermission Permission, EUWPermissionLevel Level)
{
	FUWWorldPermissionConfig& Config = PermissionConfigs.FindOrAdd(Permission);
	Config.DefaultLevel = Level;
}

void UUWWorldPermissions::SetSafetySettings(const FUWWorldSafetySettings& Settings)
{
	SafetySettings = Settings;
}

void UUWWorldPermissions::RegisterRole(const FUWWorldPlayerRole& Role)
{
	Roles.Add(Role.RoleName, Role);
}

void UUWWorldPermissions::UnregisterRole(FName RoleName)
{
	Roles.Remove(RoleName);

	// Remove role from all players
	for (auto& Pair : PlayerPermissions)
	{
		Pair.Value.Roles.Remove(RoleName);
	}
}

TArray<FUWWorldPlayerRole> UUWWorldPermissions::GetAllRoles() const
{
	TArray<FUWWorldPlayerRole> Result;
	Roles.GenerateValueArray(Result);

	// Sort by priority
	Result.Sort([](const FUWWorldPlayerRole& A, const FUWWorldPlayerRole& B) {
		return A.Priority > B.Priority;
	});

	return Result;
}

bool UUWWorldPermissions::GetRole(FName RoleName, FUWWorldPlayerRole& OutRole) const
{
	if (const FUWWorldPlayerRole* Role = Roles.Find(RoleName))
	{
		OutRole = *Role;
		return true;
	}
	return false;
}

bool UUWWorldPermissions::AssignRole(const FString& PlayerID, FName RoleName)
{
	if (!Roles.Contains(RoleName))
	{
		return false;
	}

	FUWPlayerWorldPermissions& Perms = GetOrCreatePlayerPermissions(PlayerID);

	if (!Perms.Roles.Contains(RoleName))
	{
		Perms.Roles.Add(RoleName);
		OnRoleAssigned.Broadcast(PlayerID, RoleName);
		return true;
	}

	return false;
}

bool UUWWorldPermissions::RemoveRole(const FString& PlayerID, FName RoleName)
{
	FUWPlayerWorldPermissions* Perms = PlayerPermissions.Find(PlayerID);
	if (Perms)
	{
		return Perms->Roles.Remove(RoleName) > 0;
	}
	return false;
}

TArray<FName> UUWWorldPermissions::GetPlayerRoles(const FString& PlayerID) const
{
	if (const FUWPlayerWorldPermissions* Perms = PlayerPermissions.Find(PlayerID))
	{
		return Perms->Roles;
	}
	return TArray<FName>();
}

bool UUWWorldPermissions::HasRole(const FString& PlayerID, FName RoleName) const
{
	if (const FUWPlayerWorldPermissions* Perms = PlayerPermissions.Find(PlayerID))
	{
		return Perms->Roles.Contains(RoleName);
	}
	return false;
}

FName UUWWorldPermissions::GetHighestRole(const FString& PlayerID) const
{
	TArray<FName> PlayerRoles = GetPlayerRoles(PlayerID);

	FName HighestRole = NAME_None;
	int32 HighestPriority = -1;

	for (const FName& RoleName : PlayerRoles)
	{
		if (const FUWWorldPlayerRole* Role = Roles.Find(RoleName))
		{
			if (Role->Priority > HighestPriority)
			{
				HighestPriority = Role->Priority;
				HighestRole = RoleName;
			}
		}
	}

	return HighestRole;
}

void UUWWorldPermissions::GrantPermission(const FString& PlayerID, EUWWorldPermission Permission)
{
	FUWPlayerWorldPermissions& Perms = GetOrCreatePlayerPermissions(PlayerID);
	Perms.IndividualOverrides.Add(Permission, true);
	OnPermissionChanged.Broadcast(PlayerID, Permission);
}

void UUWWorldPermissions::RevokePermission(const FString& PlayerID, EUWWorldPermission Permission)
{
	FUWPlayerWorldPermissions& Perms = GetOrCreatePlayerPermissions(PlayerID);
	Perms.IndividualOverrides.Add(Permission, false);
	OnPermissionChanged.Broadcast(PlayerID, Permission);
}

void UUWWorldPermissions::ClearPermissionOverride(const FString& PlayerID, EUWWorldPermission Permission)
{
	if (FUWPlayerWorldPermissions* Perms = PlayerPermissions.Find(PlayerID))
	{
		Perms->IndividualOverrides.Remove(Permission);
		OnPermissionChanged.Broadcast(PlayerID, Permission);
	}
}

bool UUWWorldPermissions::MutePlayer(const FString& PlayerID, int32 DurationMinutes, const FString& Reason)
{
	FUWPlayerWorldPermissions& Perms = GetOrCreatePlayerPermissions(PlayerID);

	if (DurationMinutes > 0)
	{
		Perms.MutedUntil = FDateTime::Now() + FTimespan::FromMinutes(DurationMinutes);
	}
	else
	{
		// Permanent mute (until end of session)
		Perms.MutedUntil = FDateTime::MaxValue();
	}

	RevokePermission(PlayerID, EUWWorldPermission::CanSpeak);
	RevokePermission(PlayerID, EUWWorldPermission::CanUseChat);

	return true;
}

bool UUWWorldPermissions::UnmutePlayer(const FString& PlayerID)
{
	FUWPlayerWorldPermissions* Perms = PlayerPermissions.Find(PlayerID);
	if (Perms)
	{
		Perms->MutedUntil = FDateTime::MinValue();
		ClearPermissionOverride(PlayerID, EUWWorldPermission::CanSpeak);
		ClearPermissionOverride(PlayerID, EUWWorldPermission::CanUseChat);
		return true;
	}
	return false;
}

bool UUWWorldPermissions::IsPlayerMuted(const FString& PlayerID) const
{
	if (const FUWPlayerWorldPermissions* Perms = PlayerPermissions.Find(PlayerID))
	{
		return Perms->MutedUntil > FDateTime::Now();
	}
	return false;
}

bool UUWWorldPermissions::KickPlayer(const FString& PlayerID, const FString& Reason)
{
	// Can't kick owner
	if (IsWorldOwner(PlayerID))
	{
		return false;
	}

	OnPlayerKicked.Broadcast(PlayerID, Reason);

	// Actual disconnect would be handled by Instance system
	return true;
}

bool UUWWorldPermissions::BanPlayer(const FString& PlayerID, const FString& Reason)
{
	// Can't ban owner
	if (IsWorldOwner(PlayerID))
	{
		return false;
	}

	FUWPlayerWorldPermissions& Perms = GetOrCreatePlayerPermissions(PlayerID);
	Perms.bBanned = true;
	Perms.BanReason = Reason;

	OnPlayerBanned.Broadcast(PlayerID, Reason);

	// Kick the player
	KickPlayer(PlayerID, Reason);

	return true;
}

bool UUWWorldPermissions::UnbanPlayer(const FString& PlayerID)
{
	if (FUWPlayerWorldPermissions* Perms = PlayerPermissions.Find(PlayerID))
	{
		Perms->bBanned = false;
		Perms->BanReason.Empty();
		return true;
	}
	return false;
}

bool UUWWorldPermissions::IsPlayerBanned(const FString& PlayerID) const
{
	if (const FUWPlayerWorldPermissions* Perms = PlayerPermissions.Find(PlayerID))
	{
		return Perms->bBanned;
	}
	return false;
}

TArray<FString> UUWWorldPermissions::GetBannedPlayers() const
{
	TArray<FString> Banned;

	for (const auto& Pair : PlayerPermissions)
	{
		if (Pair.Value.bBanned)
		{
			Banned.Add(Pair.Key);
		}
	}

	return Banned;
}

bool UUWWorldPermissions::IsWorldOwner(const FString& PlayerID) const
{
	return !WorldOwnerID.IsEmpty() && WorldOwnerID == PlayerID;
}

bool UUWWorldPermissions::IsModerator(const FString& PlayerID) const
{
	if (IsWorldOwner(PlayerID))
	{
		return true;
	}

	return HasRole(PlayerID, FName("Moderator"));
}

void UUWWorldPermissions::SetWorldOwner(const FString& OwnerID)
{
	WorldOwnerID = OwnerID;
}

void UUWWorldPermissions::InitializeDefaultPermissions()
{
	// Movement - everyone by default
	SetDefaultPermissionLevel(EUWWorldPermission::CanFly, EUWPermissionLevel::Everyone);
	SetDefaultPermissionLevel(EUWWorldPermission::CanTeleport, EUWPermissionLevel::Everyone);
	SetDefaultPermissionLevel(EUWWorldPermission::CanClimb, EUWPermissionLevel::Everyone);
	SetDefaultPermissionLevel(EUWWorldPermission::CanSwim, EUWPermissionLevel::Everyone);
	SetDefaultPermissionLevel(EUWWorldPermission::CanUseVehicles, EUWPermissionLevel::Everyone);
	SetDefaultPermissionLevel(EUWWorldPermission::CanPickupObjects, EUWPermissionLevel::Everyone);
	SetDefaultPermissionLevel(EUWWorldPermission::CanUseTools, EUWPermissionLevel::Everyone);

	// Avatar - everyone by default
	SetDefaultPermissionLevel(EUWWorldPermission::CanUseCustomAvatars, EUWPermissionLevel::Everyone);
	SetDefaultPermissionLevel(EUWWorldPermission::CanUseAvatarParticles, EUWPermissionLevel::Trusted);
	SetDefaultPermissionLevel(EUWWorldPermission::CanUseShaders, EUWPermissionLevel::Trusted);
	SetDefaultPermissionLevel(EUWWorldPermission::CanPlayEmotes, EUWPermissionLevel::Everyone);
	SetDefaultPermissionLevel(EUWWorldPermission::CanUseProps, EUWPermissionLevel::Everyone);

	// Social - everyone by default
	SetDefaultPermissionLevel(EUWWorldPermission::CanSpeak, EUWPermissionLevel::Everyone);
	SetDefaultPermissionLevel(EUWWorldPermission::CanUseChat, EUWPermissionLevel::Everyone);
	SetDefaultPermissionLevel(EUWWorldPermission::CanInvitePlayers, EUWPermissionLevel::Everyone);
	SetDefaultPermissionLevel(EUWWorldPermission::CanDrawPens, EUWPermissionLevel::Trusted);
	SetDefaultPermissionLevel(EUWWorldPermission::CanSpawnObjects, EUWPermissionLevel::Trusted);

	// Creation - restricted
	SetDefaultPermissionLevel(EUWWorldPermission::CanBuild, EUWPermissionLevel::Moderators);
	SetDefaultPermissionLevel(EUWWorldPermission::CanModifyWorld, EUWPermissionLevel::OwnerOnly);
	SetDefaultPermissionLevel(EUWWorldPermission::CanPlaceGadgets, EUWPermissionLevel::Moderators);
	SetDefaultPermissionLevel(EUWWorldPermission::CanScript, EUWPermissionLevel::OwnerOnly);

	// Content - everyone by default
	SetDefaultPermissionLevel(EUWWorldPermission::CanPlayAudio, EUWPermissionLevel::Everyone);
	SetDefaultPermissionLevel(EUWWorldPermission::CanPlayVideo, EUWPermissionLevel::Trusted);
	SetDefaultPermissionLevel(EUWWorldPermission::CanStreamMedia, EUWPermissionLevel::Moderators);

	// Admin - moderators only
	SetDefaultPermissionLevel(EUWWorldPermission::CanKickPlayers, EUWPermissionLevel::Moderators);
	SetDefaultPermissionLevel(EUWWorldPermission::CanBanPlayers, EUWPermissionLevel::OwnerOnly);
	SetDefaultPermissionLevel(EUWWorldPermission::CanMutePlayers, EUWPermissionLevel::Moderators);
	SetDefaultPermissionLevel(EUWWorldPermission::CanModerateContent, EUWPermissionLevel::Moderators);
}

void UUWWorldPermissions::InitializeDefaultRoles()
{
	// Owner role (implicit, but defined for consistency)
	{
		FUWWorldPlayerRole Role;
		Role.RoleName = FName("Owner");
		Role.DisplayName = NSLOCTEXT("Permissions", "RoleOwner", "Owner");
		Role.RoleColor = FLinearColor(1.0f, 0.84f, 0.0f); // Gold
		Role.Priority = 1000;
		Role.bCanManageLowerRoles = true;
		RegisterRole(Role);
	}

	// Moderator role
	{
		FUWWorldPlayerRole Role;
		Role.RoleName = FName("Moderator");
		Role.DisplayName = NSLOCTEXT("Permissions", "RoleModerator", "Moderator");
		Role.RoleColor = FLinearColor(1.0f, 0.2f, 0.2f); // Red
		Role.Priority = 500;
		Role.bCanManageLowerRoles = true;

		// Moderator permissions
		Role.PermissionOverrides.Add(EUWWorldPermission::CanKickPlayers, true);
		Role.PermissionOverrides.Add(EUWWorldPermission::CanMutePlayers, true);
		Role.PermissionOverrides.Add(EUWWorldPermission::CanModerateContent, true);
		Role.PermissionOverrides.Add(EUWWorldPermission::CanBuild, true);
		Role.PermissionOverrides.Add(EUWWorldPermission::CanPlaceGadgets, true);

		RegisterRole(Role);
	}

	// Trusted role
	{
		FUWWorldPlayerRole Role;
		Role.RoleName = FName("Trusted");
		Role.DisplayName = NSLOCTEXT("Permissions", "RoleTrusted", "Trusted");
		Role.RoleColor = FLinearColor(0.6f, 0.2f, 0.8f); // Purple
		Role.Priority = 200;
		Role.bCanManageLowerRoles = false;

		// Trusted permissions
		Role.PermissionOverrides.Add(EUWWorldPermission::CanUseAvatarParticles, true);
		Role.PermissionOverrides.Add(EUWWorldPermission::CanUseShaders, true);
		Role.PermissionOverrides.Add(EUWWorldPermission::CanDrawPens, true);
		Role.PermissionOverrides.Add(EUWWorldPermission::CanSpawnObjects, true);
		Role.PermissionOverrides.Add(EUWWorldPermission::CanPlayVideo, true);

		RegisterRole(Role);
	}

	// VIP role (for special users)
	{
		FUWWorldPlayerRole Role;
		Role.RoleName = FName("VIP");
		Role.DisplayName = NSLOCTEXT("Permissions", "RoleVIP", "VIP");
		Role.RoleColor = FLinearColor(0.0f, 0.8f, 0.8f); // Cyan
		Role.Priority = 150;
		Role.bCanManageLowerRoles = false;

		// VIP permissions - same as trusted
		Role.PermissionOverrides.Add(EUWWorldPermission::CanUseAvatarParticles, true);
		Role.PermissionOverrides.Add(EUWWorldPermission::CanUseShaders, true);

		RegisterRole(Role);
	}

	// User role (default)
	{
		FUWWorldPlayerRole Role;
		Role.RoleName = FName("User");
		Role.DisplayName = NSLOCTEXT("Permissions", "RoleUser", "User");
		Role.RoleColor = FLinearColor::White;
		Role.Priority = 0;
		Role.bCanManageLowerRoles = false;

		RegisterRole(Role);
	}
}

FUWPlayerWorldPermissions& UUWWorldPermissions::GetOrCreatePlayerPermissions(const FString& PlayerID)
{
	FUWPlayerWorldPermissions* Existing = PlayerPermissions.Find(PlayerID);
	if (Existing)
	{
		return *Existing;
	}

	FUWPlayerWorldPermissions NewPerms;
	NewPerms.PlayerID = PlayerID;
	NewPerms.Roles.Add(FName("User")); // Default role

	return PlayerPermissions.Add(PlayerID, NewPerms);
}

bool UUWWorldPermissions::MeetsTrustRequirement(const FString& PlayerID, FName RequiredRank) const
{
	// Map RequiredRank FName to EUWTrustLevel
	EUWTrustLevel RequiredLevel = EUWTrustLevel::New;
	FString RankStr = RequiredRank.ToString();
	if (RankStr.Contains(TEXT("Veteran")))
	{
		RequiredLevel = EUWTrustLevel::Veteran;
	}
	else if (RankStr.Contains(TEXT("Trusted")))
	{
		RequiredLevel = EUWTrustLevel::Trusted;
	}
	else if (RankStr.Contains(TEXT("Regular")))
	{
		RequiredLevel = EUWTrustLevel::Regular;
	}
	else if (RankStr.Contains(TEXT("New")))
	{
		RequiredLevel = EUWTrustLevel::New;
	}
	else if (RankStr.Contains(TEXT("Untrusted")))
	{
		RequiredLevel = EUWTrustLevel::Untrusted;
	}

	// Find the player's pawn and check their TrustTracker
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
	{
		if (APawn* Pawn = PC->GetPawn())
		{
			if (UUWTrustTracker* TrustTracker = Pawn->FindComponentByClass<UUWTrustTracker>())
			{
				return TrustTracker->HasMinimumTrust(RequiredLevel);
			}
		}
	}

	// If we can't find the trust tracker, deny access for safety
	return false;
}

bool UUWWorldPermissions::HasRequiredGamePass(const FString& PlayerID, const TArray<FString>& GamePasses) const
{
	if (GamePasses.Num() == 0)
	{
		return true; // No passes required
	}

	UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	if (!GI)
	{
		return false;
	}

	UUWEconomySubsystem* EconomySubsystem = GI->GetSubsystem<UUWEconomySubsystem>();
	if (!EconomySubsystem)
	{
		return false;
	}

	// Check if the player has ALL required game passes
	for (const FString& PassID : GamePasses)
	{
		if (!EconomySubsystem->HasGamePass(PassID))
		{
			return false;
		}
	}

	return true;
}

FString UUWWorldPermissions::GetLocalPlayerID() const
{
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
	{
		if (APlayerState* PS = PC->GetPlayerState<APlayerState>())
		{
			return PS->GetUniqueId().ToString();
		}
	}
	return FString();
}
