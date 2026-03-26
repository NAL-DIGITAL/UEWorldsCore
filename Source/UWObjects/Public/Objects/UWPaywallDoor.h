// UWPaywallDoor.h
#pragma once

#include "CoreMinimal.h"
#include "Objects/UWDoor.h"
#include "UWPaywallDoor.generated.h"

/**
 * A door that only opens for players who have paid credits.
 * Payment goes to the world owner via nal-users wallet transfer.
 * Non-paid players see a closed door with a payment prompt widget.
 * Collision remains active for non-paid players.
 */
UCLASS(Blueprintable, meta = (DisplayName = "Paywall Door"))
class UWOBJECTS_API AUWPaywallDoor : public AUWDoor
{
	GENERATED_BODY()

public:
	AUWPaywallDoor();

	virtual void BeginPlay() override;
	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;

	/** Price in credits to pass through */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Paywall",
		meta = (ClampMin = "0.1", ClampMax = "500.0"))
	float Price = 10.0f;

	/** Description shown in payment prompt (e.g., "Access VIP area") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Paywall")
	FText PaymentDescription;

	/** World owner who receives payment (auto-set from instance owner) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Paywall")
	FUniqueNetIdRepl PaymentRecipient;

	/** Set of player IDs who have paid (replicated to all clients) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Paywall")
	TArray<FUniqueNetIdRepl> PaidPlayers;

	/** Has the given player paid? */
	UFUNCTION(BlueprintCallable, Category = "Paywall")
	bool HasPlayerPaid(const FUniqueNetIdRepl& PlayerId) const;

	/** Server: mark a player as paid (called after successful payment) */
	UFUNCTION(BlueprintCallable, Category = "Paywall")
	void MarkPlayerPaid(const FUniqueNetIdRepl& PlayerId);

	/** Client -> Server: request payment */
	UFUNCTION(Server, Reliable)
	void ServerRequestPayment(APlayerController* PayingPlayer);

	/** Server -> Client: payment result */
	UFUNCTION(Client, Reliable)
	void ClientPaymentResult(bool bSuccess, const FText& Message);

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Check if approaching player has paid — if yes, open; if no, show prompt */
	void HandlePlayerApproach(AActor* Player);
};
