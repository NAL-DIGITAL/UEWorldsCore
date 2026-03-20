// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"
#include "Avatar/UWAvatarProfileTypes.h"
#include "UWAvatarCustomizerWidget.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnProfileEdited, const FUWAvatarProfile&, Profile);

/**
 * Three-tab customizer: Colors | Morphs | Accessories.
 * All changes fire OnProfileEdited for live preview updates.
 * Color pickers, sliders, and accessory grid are implemented in BP.
 * This C++ class provides data + events.
 */
UCLASS(Abstract, Blueprintable)
class UWAVATARUIAPI_API UUWAvatarCustomizerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Avatar|Customize")
	void SetProfile(const FUWAvatarProfile& Profile, const FUWAvatarImportMetadata& Metadata);

	UFUNCTION(BlueprintCallable, Category = "Avatar|Customize")
	const FUWAvatarProfile& GetCurrentProfile() const { return EditingProfile; }

	UFUNCTION(BlueprintCallable, Category = "Avatar|Customize")
	void RevertChanges();

	UPROPERTY(BlueprintAssignable, Category = "Avatar|Customize")
	FOnProfileEdited OnProfileEdited;

protected:
	virtual void NativeConstruct() override;

	// --- Colors ---
	UFUNCTION(BlueprintCallable, Category = "Avatar|Customize")
	void OnColorChanged(FGameplayTag SlotTag, FLinearColor NewColor);

	UFUNCTION(BlueprintCallable, Category = "Avatar|Customize")
	void OnShadeColorChanged(FGameplayTag SlotTag, FLinearColor NewColor);

	// --- Morphs ---
	UFUNCTION(BlueprintCallable, Category = "Avatar|Customize")
	void OnMorphChanged(FName MorphName, float Value);

	// --- Accessories ---
	UFUNCTION(BlueprintCallable, Category = "Avatar|Customize")
	void OnAccessoryChanged(FGameplayTag SlotTag, TSoftObjectPtr<UObject> Asset);

	UFUNCTION(BlueprintCallable, Category = "Avatar|Customize")
	void OnAccessoryRemoved(FGameplayTag SlotTag);

	/** Get available material slots for the current avatar. */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Customize")
	TArray<FGameplayTag> GetAvailableSlots() const;

	/** Get available morph targets for the current avatar. */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Customize")
	TArray<FName> GetAvailableMorphs() const;

private:
	FUWAvatarProfile EditingProfile;
	FUWAvatarProfile SavedProfile;
	FUWAvatarImportMetadata CurrentMetadata;

	void NotifyEdited();

	/** Find or create a material override entry for the given slot. */
	FUWAvatarMaterialOverride& FindOrCreateMaterialOverride(FGameplayTag SlotTag);
};
