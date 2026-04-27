// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "UWPurchasePad.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class AUWCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPurchasePadPurchasedDelegate, AUWPurchasePad*, Pad, AActor*, Buyer);

/**
 * UWPurchasePad - Tycoon-genre primitive that unlocks (spawns/shows) a set of actors
 * once a player walks onto it and pays the listed cost. Pads can chain via
 * PrerequisitePadID so areas unlock in sequence.
 *
 * Server-authoritative: clients call ServerTryPurchase(); the server validates
 * funds and ownership, then replicates bPurchased to drive client-side reveal.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWPurchasePad : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWPurchasePad();

	// ========== Components ==========

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> PadRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PadDisplayMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UTextRenderComponent> PriceTextRender;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> OverlapSphere;

	// ========== Settings ==========

	/** Cost in CurrencyID. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PurchasePad|Settings", meta = (ClampMin = "0"))
	int64 Cost = 100;

	/** Currency ID registered with UUWEconomySubsystem (FName, not GameplayTag). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PurchasePad|Settings")
	FName CurrencyID = TEXT("Cash");

	/** Actors to enable / show after a successful purchase. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PurchasePad|Settings")
	TArray<TSoftObjectPtr<AActor>> SpawnOnPurchase;

	/** Optional unlock chain. Pad is hidden / non-interactive until pad with this ID is purchased
	 *  by the same owner. NAME_None disables the gate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW PurchasePad|Settings")
	FName PrerequisitePadID = NAME_None;

	/** Stable per-pad ID (used by other pads' PrerequisitePadID). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PurchasePad|Settings")
	FName PadID = NAME_None;

	// ========== Replicated State ==========

	UPROPERTY(ReplicatedUsing = OnRep_Purchased, BlueprintReadOnly, Category = "UW PurchasePad|State")
	bool bPurchased = false;

	// ========== Queries ==========

	/** Returns true if this pad's prerequisite (if any) has been purchased on a sibling pad
	 *  belonging to the same owning actor (UWOwnershipComponent on parent). */
	UFUNCTION(BlueprintCallable, Category = "UW PurchasePad|Queries")
	bool IsAvailableFor(AActor* Player) const;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW PurchasePad|Events")
	FUWPurchasePadPurchasedDelegate OnPurchased;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnOverlapBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnRep_Purchased();

	/** Server-side purchase attempt. Validates funds, ownership chain, then commits. */
	bool TryPurchase(AActor* Buyer);

	/** Client -> server forwarder. */
	UFUNCTION(Server, Reliable)
	void ServerTryPurchase(AActor* Buyer);

	/** Show / hide the SpawnOnPurchase actors based on bPurchased. */
	void ApplyPurchasedVisuals();

	/** Refresh the displayed price text. */
	void RefreshPriceText();
};
