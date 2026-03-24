// Copyright NALWorlds Team. All Rights Reserved.

#include "Building/UWOwnershipComponent.h"
#include "UWGameplay.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

UUWOwnershipComponent::UUWOwnershipComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWOwnershipComponent::BeginPlay()
{
	Super::BeginPlay();

	// Cache initial owner for rep-notify diffing
	PreviousOwnerID = OwnershipInfo.OwnerPlayerID;
}

void UUWOwnershipComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWOwnershipComponent, OwnershipInfo);
}

// ========================================================================
// Queries
// ========================================================================

FUniqueNetIdRepl UUWOwnershipComponent::GetOwnerPlayerID() const
{
	return OwnershipInfo.OwnerPlayerID;
}

bool UUWOwnershipComponent::HasPermission(const FUniqueNetIdRepl& PlayerID, EUWPermissionLevel Required) const
{
	return OwnershipInfo.HasPermission(PlayerID, Required);
}

EUWPermissionLevel UUWOwnershipComponent::GetEffectivePermission(const FUniqueNetIdRepl& PlayerID) const
{
	return OwnershipInfo.GetEffectivePermission(PlayerID);
}

bool UUWOwnershipComponent::IsOwner(const FUniqueNetIdRepl& PlayerID) const
{
	return OwnershipInfo.OwnerPlayerID.IsValid() && OwnershipInfo.OwnerPlayerID == PlayerID;
}

// ========================================================================
// Control (public API — routes through Server RPCs)
// ========================================================================

void UUWOwnershipComponent::SetOwnerPlayer(const FUniqueNetIdRepl& NewOwnerID)
{
	if (GetOwnerRole() == ROLE_Authority)
	{
		ServerSetOwnerPlayer_Implementation(NewOwnerID);
	}
	else
	{
		ServerSetOwnerPlayer(NewOwnerID);
	}
}

void UUWOwnershipComponent::GrantPermission(const FUniqueNetIdRepl& PlayerID, EUWPermissionLevel Level)
{
	if (GetOwnerRole() == ROLE_Authority)
	{
		ServerGrantPermission_Implementation(PlayerID, Level);
	}
	else
	{
		ServerGrantPermission(PlayerID, Level);
	}
}

void UUWOwnershipComponent::RevokePermission(const FUniqueNetIdRepl& PlayerID)
{
	if (GetOwnerRole() == ROLE_Authority)
	{
		ServerRevokePermission_Implementation(PlayerID);
	}
	else
	{
		ServerRevokePermission(PlayerID);
	}
}

void UUWOwnershipComponent::SetDefaultPermission(EUWPermissionLevel Level)
{
	if (GetOwnerRole() == ROLE_Authority)
	{
		ServerSetDefaultPermission_Implementation(Level);
	}
	else
	{
		ServerSetDefaultPermission(Level);
	}
}

void UUWOwnershipComponent::SetPublic(bool bPublic)
{
	if (GetOwnerRole() == ROLE_Authority)
	{
		ServerSetPublic_Implementation(bPublic);
	}
	else
	{
		ServerSetPublic(bPublic);
	}
}

// ========================================================================
// Server RPCs
// ========================================================================

void UUWOwnershipComponent::ServerSetOwnerPlayer_Implementation(const FUniqueNetIdRepl& NewOwnerID)
{
	// Validate: caller must be current owner or Admin, or owner must be unset (first claim)
	const FUniqueNetIdRepl CallerID = GetCallingPlayerID();
	if (OwnershipInfo.OwnerPlayerID.IsValid())
	{
		if (!OwnershipInfo.HasPermission(CallerID, EUWPermissionLevel::Admin))
		{
			UE_LOG(LogUWGameplay, Warning, TEXT("UWOwnershipComponent: %s denied ownership transfer on %s (not Admin)"),
				*CallerID.ToString(), *GetOwner()->GetName());
			return;
		}
	}

	const FUniqueNetIdRepl OldOwner = OwnershipInfo.OwnerPlayerID;
	OwnershipInfo.OwnerPlayerID = NewOwnerID;
	PreviousOwnerID = OldOwner;

	OnOwnerChanged.Broadcast(OldOwner, NewOwnerID);
	K2_OnOwnerChanged(OldOwner, NewOwnerID);

	UE_LOG(LogUWGameplay, Log, TEXT("UWOwnershipComponent: %s ownership transferred from %s to %s"),
		*GetOwner()->GetName(), *OldOwner.ToString(), *NewOwnerID.ToString());
}

void UUWOwnershipComponent::ServerGrantPermission_Implementation(const FUniqueNetIdRepl& PlayerID, EUWPermissionLevel Level)
{
	// Validate: caller must be Admin
	const FUniqueNetIdRepl CallerID = GetCallingPlayerID();
	if (!OwnershipInfo.HasPermission(CallerID, EUWPermissionLevel::Admin))
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWOwnershipComponent: %s denied granting permission on %s (not Admin)"),
			*CallerID.ToString(), *GetOwner()->GetName());
		return;
	}

	// Update or add the override entry
	bool bFound = false;
	for (FUWPlayerPermission& Entry : OwnershipInfo.AllowedPlayers)
	{
		if (Entry.PlayerID == PlayerID)
		{
			Entry.PermissionLevel = Level;
			bFound = true;
			break;
		}
	}

	if (!bFound)
	{
		FUWPlayerPermission NewEntry;
		NewEntry.PlayerID = PlayerID;
		NewEntry.PermissionLevel = Level;
		OwnershipInfo.AllowedPlayers.Add(NewEntry);
	}

	OnPermissionChanged.Broadcast(PlayerID, Level);
	K2_OnPermissionChanged(PlayerID, Level);

	UE_LOG(LogUWGameplay, Log, TEXT("UWOwnershipComponent: %s granted %s permission level %d on %s"),
		*CallerID.ToString(), *PlayerID.ToString(), static_cast<int32>(Level), *GetOwner()->GetName());
}

void UUWOwnershipComponent::ServerRevokePermission_Implementation(const FUniqueNetIdRepl& PlayerID)
{
	// Validate: caller must be Admin
	const FUniqueNetIdRepl CallerID = GetCallingPlayerID();
	if (!OwnershipInfo.HasPermission(CallerID, EUWPermissionLevel::Admin))
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWOwnershipComponent: %s denied revoking permission on %s (not Admin)"),
			*CallerID.ToString(), *GetOwner()->GetName());
		return;
	}

	// Remove the override entry
	int32 RemovedCount = OwnershipInfo.AllowedPlayers.RemoveAll([&PlayerID](const FUWPlayerPermission& Entry)
	{
		return Entry.PlayerID == PlayerID;
	});

	if (RemovedCount > 0)
	{
		// After removal, the player reverts to the default (or None if private)
		EUWPermissionLevel EffectiveLevel = OwnershipInfo.GetEffectivePermission(PlayerID);
		OnPermissionChanged.Broadcast(PlayerID, EffectiveLevel);
		K2_OnPermissionChanged(PlayerID, EffectiveLevel);

		UE_LOG(LogUWGameplay, Log, TEXT("UWOwnershipComponent: %s revoked override for %s on %s (now %d)"),
			*CallerID.ToString(), *PlayerID.ToString(), *GetOwner()->GetName(), static_cast<int32>(EffectiveLevel));
	}
}

void UUWOwnershipComponent::ServerSetDefaultPermission_Implementation(EUWPermissionLevel Level)
{
	const FUniqueNetIdRepl CallerID = GetCallingPlayerID();
	if (!OwnershipInfo.HasPermission(CallerID, EUWPermissionLevel::Admin))
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWOwnershipComponent: %s denied setting default permission on %s (not Admin)"),
			*CallerID.ToString(), *GetOwner()->GetName());
		return;
	}

	OwnershipInfo.DefaultPermission = Level;

	UE_LOG(LogUWGameplay, Log, TEXT("UWOwnershipComponent: %s set default permission to %d on %s"),
		*CallerID.ToString(), static_cast<int32>(Level), *GetOwner()->GetName());
}

void UUWOwnershipComponent::ServerSetPublic_Implementation(bool bPublic)
{
	const FUniqueNetIdRepl CallerID = GetCallingPlayerID();
	if (!OwnershipInfo.HasPermission(CallerID, EUWPermissionLevel::Admin))
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWOwnershipComponent: %s denied setting public flag on %s (not Admin)"),
			*CallerID.ToString(), *GetOwner()->GetName());
		return;
	}

	OwnershipInfo.bIsPublic = bPublic;

	UE_LOG(LogUWGameplay, Log, TEXT("UWOwnershipComponent: %s set public=%s on %s"),
		*CallerID.ToString(), bPublic ? TEXT("true") : TEXT("false"), *GetOwner()->GetName());
}

// ========================================================================
// Replication Callbacks
// ========================================================================

void UUWOwnershipComponent::OnRep_OwnershipInfo()
{
	// Detect owner change
	if (!(PreviousOwnerID == OwnershipInfo.OwnerPlayerID))
	{
		OnOwnerChanged.Broadcast(PreviousOwnerID, OwnershipInfo.OwnerPlayerID);
		K2_OnOwnerChanged(PreviousOwnerID, OwnershipInfo.OwnerPlayerID);
		PreviousOwnerID = OwnershipInfo.OwnerPlayerID;
	}
}

// ========================================================================
// Internal
// ========================================================================

FUniqueNetIdRepl UUWOwnershipComponent::GetCallingPlayerID() const
{
	FUniqueNetIdRepl Result;

	AActor* OwnerActor = GetOwner();
	if (!OwnerActor)
	{
		return Result;
	}

	// If the owner is a Pawn, get the controller's PlayerState
	if (APawn* Pawn = Cast<APawn>(OwnerActor))
	{
		if (APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
		{
			if (APlayerState* PS = PC->PlayerState)
			{
				Result = PS->GetUniqueId();
			}
		}
	}
	// If the owner is a PlayerController directly
	else if (APlayerController* PC = Cast<APlayerController>(OwnerActor))
	{
		if (APlayerState* PS = PC->PlayerState)
		{
			Result = PS->GetUniqueId();
		}
	}
	// If the owner has an instigator that is a Pawn
	else if (APawn* Instigator = OwnerActor->GetInstigator())
	{
		if (APlayerController* InnerPC = Cast<APlayerController>(Instigator->GetController()))
		{
			if (APlayerState* PS = InnerPC->PlayerState)
			{
				Result = PS->GetUniqueId();
			}
		}
	}

	return Result;
}
