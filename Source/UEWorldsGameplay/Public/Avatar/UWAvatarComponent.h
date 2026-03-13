// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWAvatarTypes.h"
#include "UWAvatarComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAvatarItemEquipped, EUWAvatarSlot, Slot, const FUWEquippedAvatarItem&, Item);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAvatarItemUnequipped, EUWAvatarSlot, Slot);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnAvatarConfigurationChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnAvatarLoaded);

/**
 * Avatar component - handles avatar customization and rendering
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class UEWORLDSGAMEPLAY_API UUWAvatarComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWAvatarComponent();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// --- Configuration ---

	// Get current avatar configuration
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	FUWAvatarConfiguration GetAvatarConfiguration() const { return AvatarConfiguration; }

	// Set avatar configuration (loads and applies)
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	void SetAvatarConfiguration(const FUWAvatarConfiguration& Configuration);

	// Reset to default avatar
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	void ResetToDefault();

	// --- Equipping ---

	// Equip item to slot
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	bool EquipItem(const FUWAvatarItem& Item, FLinearColor PrimaryColor = FLinearColor::White, FLinearColor SecondaryColor = FLinearColor::White);

	// Equip item by ID
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	bool EquipItemByID(FName ItemID, FLinearColor PrimaryColor = FLinearColor::White, FLinearColor SecondaryColor = FLinearColor::White);

	// Unequip slot
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	void UnequipSlot(EUWAvatarSlot Slot);

	// Get equipped item in slot
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	bool GetEquippedItem(EUWAvatarSlot Slot, FUWEquippedAvatarItem& OutItem) const;

	// Is slot equipped
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	bool IsSlotEquipped(EUWAvatarSlot Slot) const;

	// Clear all equipped items
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	void ClearAllEquipped();

	// --- Customization ---

	// Set item color
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	void SetItemColor(EUWAvatarSlot Slot, FLinearColor PrimaryColor, FLinearColor SecondaryColor = FLinearColor::White);

	// Set body proportions
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	void SetBodyProportions(const FUWBodyProportions& Proportions);

	// Set face customization
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	void SetFaceCustomization(const FUWFaceCustomization& FaceCustomization);

	// Set skin color
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	void SetSkinColor(FLinearColor Color);

	// Set eye color
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	void SetEyeColor(FLinearColor Color);

	// Set hair color
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	void SetHairColor(FLinearColor Color);

	// Set morph target value
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	void SetMorphTarget(FName MorphName, float Value);

	// --- Outfits ---

	// Save current equipment as outfit
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	FUWAvatarOutfit SaveAsOutfit(const FString& OutfitName);

	// Apply outfit
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	bool ApplyOutfit(const FUWAvatarOutfit& Outfit);

	// --- Visibility ---

	// Set avatar visible
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	void SetAvatarVisible(bool bVisible);

	// Is avatar visible
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	bool IsAvatarVisible() const { return bIsVisible; }

	// Set slot visible (for local preview hiding)
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	void SetSlotVisible(EUWAvatarSlot Slot, bool bVisible);

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "Avatar|Events")
	FOnAvatarItemEquipped OnAvatarItemEquipped;

	UPROPERTY(BlueprintAssignable, Category = "Avatar|Events")
	FOnAvatarItemUnequipped OnAvatarItemUnequipped;

	UPROPERTY(BlueprintAssignable, Category = "Avatar|Events")
	FOnAvatarConfigurationChanged OnAvatarConfigurationChanged;

	UPROPERTY(BlueprintAssignable, Category = "Avatar|Events")
	FOnAvatarLoaded OnAvatarLoaded;

protected:
	// Current avatar configuration (replicated)
	UPROPERTY(ReplicatedUsing = OnRep_AvatarConfiguration)
	FUWAvatarConfiguration AvatarConfiguration;

	// Visibility flag
	UPROPERTY()
	bool bIsVisible = true;

	// Slot visibility
	UPROPERTY()
	TMap<EUWAvatarSlot, bool> SlotVisibility;

	// Spawned mesh components per slot
	UPROPERTY()
	TMap<EUWAvatarSlot, UMeshComponent*> SlotMeshComponents;

	// Master skeletal mesh component
	UPROPERTY()
	TWeakObjectPtr<USkeletalMeshComponent> MasterMeshComponent;

	// Dynamic material instances per slot
	UPROPERTY()
	TMap<EUWAvatarSlot, UMaterialInstanceDynamic*> SlotMaterials;

	// Rep notify for avatar config
	UFUNCTION()
	void OnRep_AvatarConfiguration();

	// Apply the current configuration to meshes
	void ApplyConfiguration();

	// Apply body proportions to skeleton
	void ApplyBodyProportions();

	// Apply face customization
	void ApplyFaceCustomization();

	// Spawn/update mesh for slot
	void UpdateSlotMesh(EUWAvatarSlot Slot, const FUWEquippedAvatarItem& EquippedItem);

	// Remove mesh for slot
	void RemoveSlotMesh(EUWAvatarSlot Slot);

	// Update material colors for slot
	void UpdateSlotMaterial(EUWAvatarSlot Slot, const FUWEquippedAvatarItem& EquippedItem);

	// Get item definition by ID
	bool GetItemDefinition(FName ItemID, FUWAvatarItem& OutItem) const;

	// Find master mesh component on owner
	USkeletalMeshComponent* FindMasterMeshComponent() const;

	// Apply hidden slots
	void ApplyHiddenSlots();
};
