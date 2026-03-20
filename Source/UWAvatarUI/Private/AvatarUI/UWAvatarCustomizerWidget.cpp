// Copyright NALWorlds Team. All Rights Reserved.

#include "AvatarUI/UWAvatarCustomizerWidget.h"
#include "UWAvatarUI.h"

void UUWAvatarCustomizerWidget::NativeConstruct()
{
	Super::NativeConstruct();
	// BP sets up visual layout (tabs, color pickers, sliders, accessory grid)
}

void UUWAvatarCustomizerWidget::SetProfile(const FUWAvatarProfile& Profile, const FUWAvatarImportMetadata& Metadata)
{
	EditingProfile = Profile;
	SavedProfile = Profile;
	CurrentMetadata = Metadata;

	UE_LOG(LogUWAvatarUI, Verbose, TEXT("SetProfile: '%s' with %d slots, %d morphs"),
		*Profile.DisplayName,
		Metadata.SlotToMaterialIndex.Num(),
		Metadata.MorphTargetNames.Num());

	OnProfileEdited.Broadcast(EditingProfile);
}

void UUWAvatarCustomizerWidget::RevertChanges()
{
	EditingProfile = SavedProfile;

	UE_LOG(LogUWAvatarUI, Log, TEXT("Reverted profile '%s' to saved state"), *EditingProfile.DisplayName);

	OnProfileEdited.Broadcast(EditingProfile);
}

void UUWAvatarCustomizerWidget::OnColorChanged(FGameplayTag SlotTag, FLinearColor NewColor)
{
	FUWAvatarMaterialOverride& Override = FindOrCreateMaterialOverride(SlotTag);
	Override.BaseColor = NewColor;
	NotifyEdited();
}

void UUWAvatarCustomizerWidget::OnShadeColorChanged(FGameplayTag SlotTag, FLinearColor NewColor)
{
	FUWAvatarMaterialOverride& Override = FindOrCreateMaterialOverride(SlotTag);
	Override.ShadeColor = NewColor;
	NotifyEdited();
}

void UUWAvatarCustomizerWidget::OnMorphChanged(FName MorphName, float Value)
{
	const float ClampedValue = FMath::Clamp(Value, 0.0f, 1.0f);

	// Find existing override or add new one
	FUWAvatarMorphOverride* Found = EditingProfile.MorphOverrides.FindByPredicate(
		[&MorphName](const FUWAvatarMorphOverride& Override)
		{
			return Override.MorphTargetName == MorphName;
		});

	if (Found)
	{
		Found->Value = ClampedValue;
	}
	else
	{
		FUWAvatarMorphOverride NewOverride;
		NewOverride.MorphTargetName = MorphName;
		NewOverride.Value = ClampedValue;
		EditingProfile.MorphOverrides.Add(NewOverride);
	}

	NotifyEdited();
}

void UUWAvatarCustomizerWidget::OnAccessoryChanged(FGameplayTag SlotTag, TSoftObjectPtr<UObject> Asset)
{
	// Find existing accessory for this slot or add new one
	FUWAvatarAccessory* Found = EditingProfile.Accessories.FindByPredicate(
		[&SlotTag](const FUWAvatarAccessory& Acc)
		{
			return Acc.SlotTag == SlotTag;
		});

	if (Found)
	{
		Found->Asset = Asset;
	}
	else
	{
		FUWAvatarAccessory NewAccessory;
		NewAccessory.SlotTag = SlotTag;
		NewAccessory.Asset = Asset;
		NewAccessory.AttachOffset = FTransform::Identity;
		EditingProfile.Accessories.Add(NewAccessory);
	}

	NotifyEdited();
}

void UUWAvatarCustomizerWidget::OnAccessoryRemoved(FGameplayTag SlotTag)
{
	EditingProfile.Accessories.RemoveAll(
		[&SlotTag](const FUWAvatarAccessory& Acc)
		{
			return Acc.SlotTag == SlotTag;
		});

	NotifyEdited();
}

TArray<FGameplayTag> UUWAvatarCustomizerWidget::GetAvailableSlots() const
{
	TArray<FGameplayTag> Slots;
	CurrentMetadata.SlotToMaterialIndex.GetKeys(Slots);
	return Slots;
}

TArray<FName> UUWAvatarCustomizerWidget::GetAvailableMorphs() const
{
	return CurrentMetadata.MorphTargetNames;
}

void UUWAvatarCustomizerWidget::NotifyEdited()
{
	EditingProfile.LastModified = FDateTime::UtcNow();
	OnProfileEdited.Broadcast(EditingProfile);
}

FUWAvatarMaterialOverride& UUWAvatarCustomizerWidget::FindOrCreateMaterialOverride(FGameplayTag SlotTag)
{
	// Search for existing override with matching slot
	for (FUWAvatarMaterialOverride& Override : EditingProfile.MaterialOverrides)
	{
		if (Override.SlotTag == SlotTag)
		{
			return Override;
		}
	}

	// Not found — create a new entry
	FUWAvatarMaterialOverride NewOverride;
	NewOverride.SlotTag = SlotTag;
	EditingProfile.MaterialOverrides.Add(NewOverride);
	return EditingProfile.MaterialOverrides.Last();
}
