// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/OnlineReplStructs.h"
#include "UWCollectorComponent.generated.h"

class UPrimitiveComponent;
class AUWPickup;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWCollectorDepositedDelegate, AActor*, Source, float, Amount);

/**
 * UWCollectorComponent - Attach to an AUWZone or to the end of an AUWConveyorBelt
 * (or any actor with a primitive overlap volume) to deposit dropped pickups into
 * the owner's currency balance.
 *
 * Server-authoritative: deposits only happen on the listen / dedicated server
 * and are routed through UUWEconomySubsystem (provider-aware).
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWCollectorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWCollectorComponent();

	/** Currency credited on each collection. Must be registered with UWEconomySubsystem. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Collector")
	FName DepositCurrency = TEXT("Cash");

	/** If true, look up the owning player via UUWOwnershipComponent on the parent actor chain. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Collector")
	bool bResolveOwnerByOwnership = true;

	/** If true, destroy the collected actor after deposit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Collector")
	bool bDestroyCollectedActor = true;

	/** Fired after a successful deposit. */
	UPROPERTY(BlueprintAssignable, Category = "UW Collector|Events")
	FUWCollectorDepositedDelegate OnDeposited;

	/** Resolve which player should be credited. NetID may be invalid in single-player. */
	UFUNCTION(BlueprintCallable, Category = "UW Collector")
	FUniqueNetIdRepl ResolveOwnerNetID() const;

	/** Deposit Amount of DepositCurrency to the player identified by NetID
	 *  (or the local player if NetID is invalid). Server only. */
	UFUNCTION(BlueprintCallable, Category = "UW Collector")
	bool DepositToPlayer(const FUniqueNetIdRepl& NetID, float Amount);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Bound to all primitive components on the owner. */
	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/** Walk the owner chain looking for a UUWOwnershipComponent. */
	class UUWOwnershipComponent* FindOwnershipComponent() const;

private:
	/** Tracked components we subscribed to, so we can unbind on EndPlay. */
	TArray<TWeakObjectPtr<UPrimitiveComponent>> BoundComponents;

	/** Extract a deposit value (DropValue equivalent) from a collected actor. */
	bool ExtractDepositValue(AActor* Source, float& OutValue) const;
};
