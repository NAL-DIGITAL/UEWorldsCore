// UWNetworkAuthority.h
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "UWNetworkAuthority.generated.h"

/** Network topology for a game session */
UENUM(BlueprintType)
enum class EUWNetworkTopology : uint8
{
	/** Traditional UE dedicated/listen server — server has full authority */
	Dedicated	UMETA(DisplayName = "Dedicated Server"),

	/** Distributed authority — each player controls actors they spawned, listen server validates */
	Shared		UMETA(DisplayName = "Shared (Distributed Authority)")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAuthorityChanged, AActor*, Actor, bool, bHasAuthority);
DECLARE_DELEGATE_OneParam(FOnAuthorityResult, bool /* bGranted */);

UINTERFACE(MinimalAPI, BlueprintType, meta = (CannotImplementInterfaceInBlueprint))
class UUWNetworkAuthority : public UInterface
{
	GENERATED_BODY()
};

/**
 * Abstracts network authority checks so game logic is topology-agnostic.
 * In Dedicated mode: delegates to UE native HasAuthority().
 * In Shared mode: checks per-actor AuthorityPlayerId.
 */
class UEWORLDSCORE_API IUWNetworkAuthority
{
	GENERATED_BODY()

public:
	/** Does the local player have authority to modify this actor? */
	virtual bool HasAuthorityOver(const AActor* Actor) const = 0;

	/** Request authority over an actor (async — host validates). Callback: true if granted. */
	virtual void RequestAuthority(AActor* Actor, FOnAuthorityResult Callback) = 0;

	/** Release authority back to host */
	virtual void ReleaseAuthority(AActor* Actor) = 0;

	/** Current network topology */
	virtual EUWNetworkTopology GetTopology() const = 0;
};
