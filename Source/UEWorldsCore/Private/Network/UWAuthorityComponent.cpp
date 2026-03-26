// UWAuthorityComponent.cpp
#include "Network/UWAuthorityComponent.h"
#include "Primitives/UWPrimitive.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

// Forward declare — UWConnect module provides the subsystem
// We use GetSubsystem at runtime to avoid hard module dependency
#include "Subsystems/GameInstanceSubsystem.h"

UUWAuthorityComponent::UUWAuthorityComponent()
{
	SetIsReplicatedByDefault(true);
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

	const FUniqueNetIdRepl& CurrentAuth = Target->AuthorityPlayerId;
	const FUniqueNetIdRepl& RequesterId = PC->GetUniqueID();

	// Allow if: no current authority, or requester already has it
	const bool bCanGrant = !CurrentAuth.IsValid() || CurrentAuth == RequesterId;

	if (bCanGrant)
	{
		const FUniqueNetIdRepl OldAuth = Target->AuthorityPlayerId;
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

void UUWAuthorityComponent::ServerReleaseAuthority_Implementation(AUWPrimitive* Target)
{
	if (!Target) return;

	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC) return;

	// Only release if the requester actually has authority
	if (Target->AuthorityPlayerId == PC->GetUniqueID())
	{
		Target->AuthorityPlayerId = FUniqueNetIdRepl();
		MARK_PROPERTY_DIRTY_FROM_NAME(AUWPrimitive, AuthorityPlayerId, Target);
	}
}
