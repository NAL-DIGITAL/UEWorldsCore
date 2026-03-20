// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWEquipmentVisualBridge.generated.h"

class UUWItem;
class UUWInventoryComponent;

/**
 * UUWEquipmentVisualBridge -- translates UWInventory equipment events into ALSXT mesh slot visuals.
 *
 * Listens to UUWInventoryComponent::OnItemEquipped (single delegate with bEquipped flag).
 * Maps UW equipment slot tags to ALSXT mesh component names.
 * In VRM mode, falls back to bone-attached actor spawning.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWCHARACTER_API UUWEquipmentVisualBridge : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWEquipmentVisualBridge();

	virtual void BeginPlay() override;

	/** Map UW equipment slot tag to ALSXT mesh component name. Returns NAME_None for weapon slots (bone-attach). */
	UFUNCTION(BlueprintCallable, Category = "UW|Bridge")
	static FName GetALSXTSlotName(const FGameplayTag& SlotTag);

private:
	UFUNCTION()
	void OnItemEquipped(UUWInventoryComponent* Inventory, UUWItem* Item, FGameplayTag SlotTag, bool bEquipped);

	void SetSlotMesh(const FName& SlotName, USkeletalMesh* Mesh);
	void ClearSlotMesh(const FName& SlotName);

	static TMap<FGameplayTag, FName> SlotTagToALSXTName;
	static bool bMapInitialized;
	static void InitializeSlotMap();
};
