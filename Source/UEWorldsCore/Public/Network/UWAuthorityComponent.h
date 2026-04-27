// UWAuthorityComponent.h
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Network/UWNetworkAuthority.h"
#include "UWAuthorityComponent.generated.h"

class AUWPrimitive;

/**
 * Attached to PlayerController. Provides RPCs for authority requests in Shared mode.
 * In Dedicated mode, this component is dormant.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UEWORLDSCORE_API UUWAuthorityComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWAuthorityComponent();

	/** Client -> Server: request authority over a primitive */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerRequestAuthority(AUWPrimitive* Target);

	/** Server -> Client: authority request result */
	UFUNCTION(Client, Reliable)
	void ClientAuthorityResult(AUWPrimitive* Target, bool bGranted);

	/** Client -> Server: release authority */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerReleaseAuthority(AUWPrimitive* Target);

	/** Pending callback for async authority requests */
	TMap<TWeakObjectPtr<AUWPrimitive>, FOnAuthorityResult> PendingRequests;
};
