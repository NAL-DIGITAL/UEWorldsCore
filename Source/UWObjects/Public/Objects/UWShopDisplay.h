// UWShopDisplay.h
#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "GameplayTagContainer.h"
#include "UWShopDisplay.generated.h"

class UUWItem;

UENUM(BlueprintType)
enum class EUWShopDisplayMode : uint8
{
	Pedestal	UMETA(DisplayName = "Pedestal (Static Mesh)"),
	Mannequin	UMETA(DisplayName = "Mannequin (Skeletal Mesh)"),
	Rotating	UMETA(DisplayName = "Rotating Platform")
};

USTRUCT(BlueprintType)
struct UWOBJECTS_API FUWDisplayItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.1"))
	float Price = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSoftObjectPtr<UStaticMesh> PreviewMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSoftObjectPtr<USkeletalMesh> PreviewSkelMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTagContainer ItemTags;

	/** Item data asset to grant on purchase. If set, this is used to add the item to the buyer's inventory. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSoftObjectPtr<UUWItem> ItemAsset;
};

/**
 * Displays purchasable items in the world.
 * Players can browse and buy items — payment goes to the world owner.
 */
UCLASS(Blueprintable, meta = (DisplayName = "Shop Display"))
class UWOBJECTS_API AUWShopDisplay : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWShopDisplay();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Shop")
	TArray<FUWDisplayItem> Items;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shop")
	EUWShopDisplayMode DisplayMode = EUWShopDisplayMode::Pedestal;

	/** Revenue recipient (defaults to world owner) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Shop")
	FUniqueNetIdRepl ShopOwner;

	/** Currently displayed item index */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Shop")
	int32 CurrentDisplayIndex = 0;

	/** Client -> Server: purchase an item by index */
	UFUNCTION(Server, Reliable)
	void ServerPurchaseItem(APlayerController* Buyer, int32 ItemIndex);

	/** Server -> Client: purchase result */
	UFUNCTION(Client, Reliable)
	void ClientPurchaseResult(int32 ItemIndex, bool bSuccess, const FText& Message);

	/** Cycle to next item on display */
	UFUNCTION(BlueprintCallable, Category = "Shop")
	void NextItem();

	/** Cycle to previous item on display */
	UFUNCTION(BlueprintCallable, Category = "Shop")
	void PreviousItem();

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shop")
	TObjectPtr<UStaticMeshComponent> DisplayMeshComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shop")
	TObjectPtr<USkeletalMeshComponent> DisplaySkelMeshComponent;
};
