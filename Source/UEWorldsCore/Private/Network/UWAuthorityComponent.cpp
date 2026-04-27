// UWAuthorityComponent.cpp
#include "Network/UWAuthorityComponent.h"
#include "Primitives/UWPrimitive.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/World.h"
#include "Net/Core/PushModel/PushModel.h"

// Forward declare — UWConnect module provides the subsystem
// We use GetSubsystem at runtime to avoid hard module dependency
#include "Subsystems/GameInstanceSubsystem.h"

UUWAuthorityComponent::UUWAuthorityComponent()
{
	SetIsReplicatedByDefault(true);
}

bool UUWAuthorityComponent::ServerRequestAuthority_Validate(AUWPrimitive* Target)
{
	// Reject malformed RPCs at the dispatcher layer
	if (Target == nullptr) return false;
	if (Cast<APlayerController>(GetOwner()) == nullptr) return false;
	return true;
}

void UUWAuthorityComponent::ServerRequestAuthority_Implementation(AUWPrimitive* Target)
{
	if (!Target) return;

	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC)
	{
		ClientAuthorityResult(Target, false);
		return;
	}

	// SECURITY: PlayerState may be null momentarily during connect/seamless travel.
	// We MUST NOT allow such a request to spoof "empty == empty" against another empty
	// AuthorityPlayerId and silently grant control.
	if (PC->PlayerState == nullptr)
	{
		ClientAuthorityResult(Target, false);
		return;
	}

	const FUniqueNetIdRepl RequesterId = PC->PlayerState->GetUniqueId();
	if (!RequesterId.IsValid())
	{
		// Empty NetID — refuse rather than write garbage authority into Target.
		ClientAuthorityResult(Target, false);
		return;
	}

	const FUniqueNetIdRepl& CurrentAuth = Target->AuthorityPlayerId;

	// Allow if: no current authority, or requester already has it
	const bool bCanGrant = !CurrentAuth.IsValid() || CurrentAuth == RequesterId;

	if (bCanGrant)
	{
		Target->AuthorityPlayerId = RequesterId;
		MARK_PROPERTY_DIRTY_FROM_NAME(AUWPrimitive, AuthorityPlayerId, Target);
		ClientAuthorityResult(Target, true);
	}
	else
	{
		ClientAuthorityResult(Target, false);
	}
}

void UUWAuthorityComponent::ClientAuthorityResult_Implementation(AUWPrimitive* Target, bool bGranted)
{
	if (FOnAuthorityResult* Callback = PendingRequests.Find(Target))
	{
		Callback->ExecuteIfBound(bGranted);
		PendingRequests.Remove(Target);
	}
}

bool UUWAuthorityComponent::ServerReleaseAuthority_Validate(AUWPrimitive* Target)
{
	if (Target == nullptr) return false;
	if (Cast<APlayerController>(GetOwner()) == nullptr) return false;
	return true;
}

void UUWAuthorityComponent::ServerReleaseAuthority_Implementation(AUWPrimitive* Target)
{
	if (!Target) return;

	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC) return;

	// SECURITY: must have a real PlayerState. Without it, NetId is empty
	// and we'd otherwise compare empty==empty and wipe whoever currently holds authority.
	if (PC->PlayerState == nullptr)
	{
		return;
	}

	const FUniqueNetIdRepl ReleaserId = PC->PlayerState->GetUniqueId();
	if (!ReleaserId.IsValid())
	{
		return;
	}

	// Only release if the requester actually has authority
	if (Target->AuthorityPlayerId.IsValid() && Target->AuthorityPlayerId == ReleaserId)
	{
		Target->AuthorityPlayerId = FUniqueNetIdRepl();
		MARK_PROPERTY_DIRTY_FROM_NAME(AUWPrimitive, AuthorityPlayerId, Target);
	}
}
