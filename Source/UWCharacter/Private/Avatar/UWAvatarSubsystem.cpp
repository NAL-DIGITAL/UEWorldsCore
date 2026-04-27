// Copyright NALWorlds Team. All Rights Reserved.

#include "Avatar/UWAvatarSubsystem.h"
#include "Kismet/GameplayStatics.h"

void UUWAvatarSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	InitializeDefaultItems();
	InitializeColorPresets();
	LoadSavedData();
}

void UUWAvatarSubsystem::Deinitialize()
{
	SaveData();
	Super::Deinitialize();
}

TArray<FUWAvatarItem> UUWAvatarSubsystem::GetAllAvatarItems() const
{
	TArray<FUWAvatarItem> Items;
	AvatarItems.GenerateValueArray(Items);
	return Items;
}

TArray<FUWAvatarItem> UUWAvatarSubsystem::GetItemsBySlot(EUWAvatarSlot Slot) const
{
	TArray<FUWAvatarItem> Result;

	for (const auto& Pair : AvatarItems)
	{
		if (Pair.Value.Slot == Slot)
		{
			Result.Add(Pair.Value);
		}
	}

	return Result;
}

TArray<FUWAvatarItem> UUWAvatarSubsystem::GetItemsByRarity(EUWAvatarItemRarity Rarity) const
{
	TArray<FUWAvatarItem> Result;

	for (const auto& Pair : AvatarItems)
	{
		if (Pair.Value.Rarity == Rarity)
		{
			Result.Add(Pair.Value);
		}
	}

	return Result;
}

TArray<FUWAvatarItem> UUWAvatarSubsystem::GetItemsByTag(FGameplayTag Tag) const
{
	TArray<FUWAvatarItem> Result;

	for (const auto& Pair : AvatarItems)
	{
		if (Pair.Value.Tags.HasTag(Tag))
		{
			Result.Add(Pair.Value);
		}
	}

	return Result;
}

TArray<FUWAvatarItem> UUWAvatarSubsystem::GetDefaultItems() const
{
	TArray<FUWAvatarItem> Result;

	for (const auto& Pair : AvatarItems)
	{
		if (Pair.Value.bIsDefault)
		{
			Result.Add(Pair.Value);
		}
	}

	return Result;
}

bool UUWAvatarSubsystem::GetAvatarItem(FName ItemID, FUWAvatarItem& OutItem) const
{
	if (const FUWAvatarItem* Item = AvatarItems.Find(ItemID))
	{
		OutItem = *Item;
		return true;
	}
	return false;
}

void UUWAvatarSubsystem::RegisterAvatarItem(const FUWAvatarItem& Item)
{
	AvatarItems.Add(Item.ItemID, Item);
}

bool UUWAvatarSubsystem::OwnsItem(FName ItemID) const
{
	// Default items are always owned
	if (const FUWAvatarItem* Item = AvatarItems.Find(ItemID))
	{
		if (Item->bIsDefault)
		{
			return true;
		}
	}

	return OwnedItems.Contains(ItemID);
}

bool UUWAvatarSubsystem::UnlockItem(FName ItemID)
{
	if (OwnsItem(ItemID))
	{
		return false;
	}

	FUWAvatarItem Item;
	if (!GetAvatarItem(ItemID, Item))
	{
		return false;
	}

	OwnedItems.Add(ItemID);
	OnAvatarItemUnlocked.Broadcast(Item);

	SaveData();
	return true;
}

TArray<FUWAvatarItem> UUWAvatarSubsystem::GetOwnedItemsBySlot(EUWAvatarSlot Slot) const
{
	TArray<FUWAvatarItem> Result;

	for (const auto& Pair : AvatarItems)
	{
		if (Pair.Value.Slot == Slot && OwnsItem(Pair.Key))
		{
			Result.Add(Pair.Value);
		}
	}

	return Result;
}

bool UUWAvatarSubsystem::GetSavedAvatar(const FString& AvatarID, FUWAvatarConfiguration& OutAvatar) const
{
	for (const FUWAvatarConfiguration& Avatar : SavedAvatars)
	{
		if (Avatar.AvatarID == AvatarID)
		{
			OutAvatar = Avatar;
			return true;
		}
	}
	return false;
}

bool UUWAvatarSubsystem::SaveAvatar(const FUWAvatarConfiguration& Avatar)
{
	// Check if updating existing
	for (int32 i = 0; i < SavedAvatars.Num(); i++)
	{
		if (SavedAvatars[i].AvatarID == Avatar.AvatarID)
		{
			SavedAvatars[i] = Avatar;
			SavedAvatars[i].ModifiedAt = FDateTime::Now();
			OnAvatarSaved.Broadcast(Avatar.AvatarID);
			SaveData();
			return true;
		}
	}

	// New avatar
	if (SavedAvatars.Num() >= MaxAvatars)
	{
		return false;
	}

	FUWAvatarConfiguration NewAvatar = Avatar;
	if (NewAvatar.AvatarID.IsEmpty())
	{
		NewAvatar.AvatarID = FGuid::NewGuid().ToString();
	}
	NewAvatar.CreatedAt = FDateTime::Now();
	NewAvatar.ModifiedAt = FDateTime::Now();

	SavedAvatars.Add(NewAvatar);
	OnAvatarSaved.Broadcast(NewAvatar.AvatarID);
	SaveData();
	return true;
}

bool UUWAvatarSubsystem::DeleteAvatar(const FString& AvatarID)
{
	for (int32 i = 0; i < SavedAvatars.Num(); i++)
	{
		if (SavedAvatars[i].AvatarID == AvatarID)
		{
			SavedAvatars.RemoveAt(i);
			OnAvatarDeleted.Broadcast(AvatarID);
			SaveData();
			return true;
		}
	}
	return false;
}

void UUWAvatarSubsystem::SetCurrentAvatar(const FUWAvatarConfiguration& Avatar)
{
	CurrentAvatar = Avatar;
}

bool UUWAvatarSubsystem::GetSavedOutfit(const FString& OutfitID, FUWAvatarOutfit& OutOutfit) const
{
	for (const FUWAvatarOutfit& Outfit : SavedOutfits)
	{
		if (Outfit.OutfitID == OutfitID)
		{
			OutOutfit = Outfit;
			return true;
		}
	}
	return false;
}

bool UUWAvatarSubsystem::SaveOutfit(const FUWAvatarOutfit& Outfit)
{
	// Check if updating existing
	for (int32 i = 0; i < SavedOutfits.Num(); i++)
	{
		if (SavedOutfits[i].OutfitID == Outfit.OutfitID)
		{
			SavedOutfits[i] = Outfit;
			OnOutfitSaved.Broadcast(Outfit.OutfitID);
			SaveData();
			return true;
		}
	}

	// New outfit
	if (SavedOutfits.Num() >= MaxOutfits)
	{
		return false;
	}

	FUWAvatarOutfit NewOutfit = Outfit;
	if (NewOutfit.OutfitID.IsEmpty())
	{
		NewOutfit.OutfitID = FGuid::NewGuid().ToString();
	}
	NewOutfit.CreatedAt = FDateTime::Now();

	SavedOutfits.Add(NewOutfit);
	OnOutfitSaved.Broadcast(NewOutfit.OutfitID);
	SaveData();
	return true;
}

bool UUWAvatarSubsystem::DeleteOutfit(const FString& OutfitID)
{
	for (int32 i = 0; i < SavedOutfits.Num(); i++)
	{
		if (SavedOutfits[i].OutfitID == OutfitID)
		{
			SavedOutfits.RemoveAt(i);
			SaveData();
			return true;
		}
	}
	return false;
}

TArray<FLinearColor> UUWAvatarSubsystem::GetColorPresetsByName(FName PresetName) const
{
	for (const FUWColorPreset& Preset : ColorPresets)
	{
		if (Preset.PresetID == PresetName)
		{
			return Preset.Colors;
		}
	}
	return TArray<FLinearColor>();
}

FUWAvatarConfiguration UUWAvatarSubsystem::GenerateRandomAvatar() const
{
	FUWAvatarConfiguration RandomAvatar;
	RandomAvatar.AvatarID = FGuid::NewGuid().ToString();
	RandomAvatar.DisplayName = TEXT("Random Avatar");

	// Randomize body proportions
	RandomAvatar.BodyProportions.Height = FMath::RandRange(0.8f, 1.2f);
	RandomAvatar.BodyProportions.MuscleDefinition = FMath::RandRange(0.0f, 1.0f);
	RandomAvatar.BodyProportions.BodyFat = FMath::RandRange(0.0f, 1.0f);

	// Randomize face colors
	TArray<FLinearColor> SkinColors = GetColorPresetsByName(FName("Skin"));
	if (SkinColors.Num() > 0)
	{
		RandomAvatar.FaceCustomization.SkinColor = SkinColors[FMath::RandRange(0, SkinColors.Num() - 1)];
	}

	TArray<FLinearColor> EyeColors = GetColorPresetsByName(FName("Eyes"));
	if (EyeColors.Num() > 0)
	{
		RandomAvatar.FaceCustomization.EyeColor = EyeColors[FMath::RandRange(0, EyeColors.Num() - 1)];
	}

	TArray<FLinearColor> HairColors = GetColorPresetsByName(FName("Hair"));
	if (HairColors.Num() > 0)
	{
		RandomAvatar.FaceCustomization.HairColor = HairColors[FMath::RandRange(0, HairColors.Num() - 1)];
	}

	// Randomize equipped items
	TArray<EUWAvatarSlot> SlotsToRandomize = {
		EUWAvatarSlot::Hair,
		EUWAvatarSlot::Top,
		EUWAvatarSlot::Bottom,
		EUWAvatarSlot::Shoes
	};

	for (EUWAvatarSlot Slot : SlotsToRandomize)
	{
		FUWAvatarItem RandomItem = GetRandomItemForSlot(Slot);
		if (!RandomItem.ItemID.IsNone())
		{
			FUWEquippedAvatarItem Equipped;
			Equipped.ItemID = RandomItem.ItemID;
			Equipped.PrimaryColor = RandomItem.DefaultColor;
			RandomAvatar.EquippedItems.Add(FUWEquippedSlotItem(Slot, Equipped));
		}
	}

	return RandomAvatar;
}

FUWAvatarItem UUWAvatarSubsystem::GetRandomItemForSlot(EUWAvatarSlot Slot) const
{
	TArray<FUWAvatarItem> SlotItems = GetOwnedItemsBySlot(Slot);

	if (SlotItems.Num() == 0)
	{
		SlotItems = GetItemsBySlot(Slot);
		// Filter to default items only
		SlotItems = SlotItems.FilterByPredicate([](const FUWAvatarItem& Item) {
			return Item.bIsDefault;
		});
	}

	if (SlotItems.Num() > 0)
	{
		return SlotItems[FMath::RandRange(0, SlotItems.Num() - 1)];
	}

	return FUWAvatarItem();
}

void UUWAvatarSubsystem::InitializeDefaultItems()
{
	// Default hair styles
	{
		FUWAvatarItem Item;
		Item.ItemID = FName("Hair_Short");
		Item.DisplayName = NSLOCTEXT("Avatar", "HairShort", "Short Hair");
		Item.Slot = EUWAvatarSlot::Hair;
		Item.Rarity = EUWAvatarItemRarity::Common;
		Item.bIsDefault = true;
		Item.bSupportsColor = true;
		Item.DefaultColor = FLinearColor(0.1f, 0.05f, 0.02f);
		AvatarItems.Add(Item.ItemID, Item);
	}
	{
		FUWAvatarItem Item;
		Item.ItemID = FName("Hair_Long");
		Item.DisplayName = NSLOCTEXT("Avatar", "HairLong", "Long Hair");
		Item.Slot = EUWAvatarSlot::Hair;
		Item.Rarity = EUWAvatarItemRarity::Common;
		Item.bIsDefault = true;
		Item.bSupportsColor = true;
		Item.DefaultColor = FLinearColor(0.1f, 0.05f, 0.02f);
		AvatarItems.Add(Item.ItemID, Item);
	}
	{
		FUWAvatarItem Item;
		Item.ItemID = FName("Hair_Spiky");
		Item.DisplayName = NSLOCTEXT("Avatar", "HairSpiky", "Spiky Hair");
		Item.Slot = EUWAvatarSlot::Hair;
		Item.Rarity = EUWAvatarItemRarity::Uncommon;
		Item.bIsDefault = true;
		Item.bSupportsColor = true;
		Item.DefaultColor = FLinearColor(0.1f, 0.05f, 0.02f);
		AvatarItems.Add(Item.ItemID, Item);
	}

	// Default tops
	{
		FUWAvatarItem Item;
		Item.ItemID = FName("Top_TShirt");
		Item.DisplayName = NSLOCTEXT("Avatar", "TShirt", "T-Shirt");
		Item.Slot = EUWAvatarSlot::Top;
		Item.Rarity = EUWAvatarItemRarity::Common;
		Item.bIsDefault = true;
		Item.bSupportsColor = true;
		Item.DefaultColor = FLinearColor::White;
		AvatarItems.Add(Item.ItemID, Item);
	}
	{
		FUWAvatarItem Item;
		Item.ItemID = FName("Top_Hoodie");
		Item.DisplayName = NSLOCTEXT("Avatar", "Hoodie", "Hoodie");
		Item.Slot = EUWAvatarSlot::Top;
		Item.Rarity = EUWAvatarItemRarity::Common;
		Item.bIsDefault = true;
		Item.bSupportsColor = true;
		Item.DefaultColor = FLinearColor(0.3f, 0.3f, 0.3f);
		AvatarItems.Add(Item.ItemID, Item);
	}
	{
		FUWAvatarItem Item;
		Item.ItemID = FName("Top_Jacket");
		Item.DisplayName = NSLOCTEXT("Avatar", "Jacket", "Jacket");
		Item.Slot = EUWAvatarSlot::Top;
		Item.Rarity = EUWAvatarItemRarity::Uncommon;
		Item.bIsDefault = true;
		Item.bSupportsColor = true;
		Item.bSupportsSecondaryColor = true;
		Item.DefaultColor = FLinearColor(0.1f, 0.1f, 0.2f);
		AvatarItems.Add(Item.ItemID, Item);
	}

	// Default bottoms
	{
		FUWAvatarItem Item;
		Item.ItemID = FName("Bottom_Jeans");
		Item.DisplayName = NSLOCTEXT("Avatar", "Jeans", "Jeans");
		Item.Slot = EUWAvatarSlot::Bottom;
		Item.Rarity = EUWAvatarItemRarity::Common;
		Item.bIsDefault = true;
		Item.bSupportsColor = true;
		Item.DefaultColor = FLinearColor(0.1f, 0.2f, 0.4f);
		AvatarItems.Add(Item.ItemID, Item);
	}
	{
		FUWAvatarItem Item;
		Item.ItemID = FName("Bottom_Shorts");
		Item.DisplayName = NSLOCTEXT("Avatar", "Shorts", "Shorts");
		Item.Slot = EUWAvatarSlot::Bottom;
		Item.Rarity = EUWAvatarItemRarity::Common;
		Item.bIsDefault = true;
		Item.bSupportsColor = true;
		Item.DefaultColor = FLinearColor(0.2f, 0.2f, 0.2f);
		AvatarItems.Add(Item.ItemID, Item);
	}
	{
		FUWAvatarItem Item;
		Item.ItemID = FName("Bottom_Skirt");
		Item.DisplayName = NSLOCTEXT("Avatar", "Skirt", "Skirt");
		Item.Slot = EUWAvatarSlot::Bottom;
		Item.Rarity = EUWAvatarItemRarity::Common;
		Item.bIsDefault = true;
		Item.bSupportsColor = true;
		Item.DefaultColor = FLinearColor(0.4f, 0.2f, 0.3f);
		AvatarItems.Add(Item.ItemID, Item);
	}

	// Default shoes
	{
		FUWAvatarItem Item;
		Item.ItemID = FName("Shoes_Sneakers");
		Item.DisplayName = NSLOCTEXT("Avatar", "Sneakers", "Sneakers");
		Item.Slot = EUWAvatarSlot::Shoes;
		Item.Rarity = EUWAvatarItemRarity::Common;
		Item.bIsDefault = true;
		Item.bSupportsColor = true;
		Item.DefaultColor = FLinearColor::White;
		AvatarItems.Add(Item.ItemID, Item);
	}
	{
		FUWAvatarItem Item;
		Item.ItemID = FName("Shoes_Boots");
		Item.DisplayName = NSLOCTEXT("Avatar", "Boots", "Boots");
		Item.Slot = EUWAvatarSlot::Shoes;
		Item.Rarity = EUWAvatarItemRarity::Uncommon;
		Item.bIsDefault = true;
		Item.bSupportsColor = true;
		Item.DefaultColor = FLinearColor(0.1f, 0.05f, 0.02f);
		AvatarItems.Add(Item.ItemID, Item);
	}

	// Default accessories
	{
		FUWAvatarItem Item;
		Item.ItemID = FName("Hat_Cap");
		Item.DisplayName = NSLOCTEXT("Avatar", "Cap", "Baseball Cap");
		Item.Slot = EUWAvatarSlot::Hat;
		Item.Rarity = EUWAvatarItemRarity::Common;
		Item.bIsDefault = true;
		Item.bSupportsColor = true;
		Item.DefaultColor = FLinearColor(0.2f, 0.1f, 0.1f);
		Item.AttachSocket = FName("head");
		AvatarItems.Add(Item.ItemID, Item);
	}
	{
		FUWAvatarItem Item;
		Item.ItemID = FName("Glasses_Normal");
		Item.DisplayName = NSLOCTEXT("Avatar", "Glasses", "Glasses");
		Item.Slot = EUWAvatarSlot::Glasses;
		Item.Rarity = EUWAvatarItemRarity::Common;
		Item.bIsDefault = true;
		Item.bSupportsColor = true;
		Item.DefaultColor = FLinearColor::Black;
		Item.AttachSocket = FName("head");
		AvatarItems.Add(Item.ItemID, Item);
	}
}

void UUWAvatarSubsystem::InitializeColorPresets()
{
	// Skin color presets
	{
		FUWColorPreset Preset;
		Preset.PresetID = FName("Skin");
		Preset.DisplayName = NSLOCTEXT("Avatar", "SkinColors", "Skin Colors");
		Preset.Colors = {
			FLinearColor(1.0f, 0.87f, 0.77f),    // Light
			FLinearColor(0.87f, 0.72f, 0.53f),   // Light medium
			FLinearColor(0.76f, 0.57f, 0.42f),   // Medium
			FLinearColor(0.55f, 0.38f, 0.26f),   // Medium dark
			FLinearColor(0.36f, 0.24f, 0.14f),   // Dark
			FLinearColor(0.24f, 0.15f, 0.09f),   // Very dark
			FLinearColor(0.95f, 0.75f, 0.6f),    // Warm light
			FLinearColor(0.7f, 0.5f, 0.4f)       // Warm medium
		};
		ColorPresets.Add(Preset);
	}

	// Eye color presets
	{
		FUWColorPreset Preset;
		Preset.PresetID = FName("Eyes");
		Preset.DisplayName = NSLOCTEXT("Avatar", "EyeColors", "Eye Colors");
		Preset.Colors = {
			FLinearColor(0.4f, 0.26f, 0.13f),    // Brown
			FLinearColor(0.2f, 0.4f, 0.2f),      // Green
			FLinearColor(0.3f, 0.4f, 0.6f),      // Blue
			FLinearColor(0.45f, 0.35f, 0.25f),   // Hazel
			FLinearColor(0.2f, 0.2f, 0.2f),      // Dark
			FLinearColor(0.6f, 0.6f, 0.6f),      // Gray
			FLinearColor(0.5f, 0.2f, 0.4f),      // Violet
			FLinearColor(0.6f, 0.4f, 0.1f)       // Amber
		};
		ColorPresets.Add(Preset);
	}

	// Hair color presets
	{
		FUWColorPreset Preset;
		Preset.PresetID = FName("Hair");
		Preset.DisplayName = NSLOCTEXT("Avatar", "HairColors", "Hair Colors");
		Preset.Colors = {
			FLinearColor(0.05f, 0.02f, 0.01f),   // Black
			FLinearColor(0.25f, 0.15f, 0.08f),   // Dark Brown
			FLinearColor(0.4f, 0.25f, 0.1f),     // Brown
			FLinearColor(0.55f, 0.35f, 0.15f),   // Light Brown
			FLinearColor(0.85f, 0.7f, 0.4f),     // Blonde
			FLinearColor(0.95f, 0.85f, 0.6f),    // Light Blonde
			FLinearColor(0.55f, 0.25f, 0.1f),    // Auburn
			FLinearColor(0.8f, 0.4f, 0.2f),      // Red
			FLinearColor(0.7f, 0.7f, 0.7f),      // Gray
			FLinearColor(1.0f, 1.0f, 1.0f),      // White
			FLinearColor(0.8f, 0.2f, 0.5f),      // Pink
			FLinearColor(0.3f, 0.5f, 0.9f),      // Blue
			FLinearColor(0.5f, 0.2f, 0.8f),      // Purple
			FLinearColor(0.2f, 0.8f, 0.5f)       // Teal
		};
		ColorPresets.Add(Preset);
	}

	// General color presets for clothing
	{
		FUWColorPreset Preset;
		Preset.PresetID = FName("Clothing");
		Preset.DisplayName = NSLOCTEXT("Avatar", "ClothingColors", "Clothing Colors");
		Preset.Colors = {
			FLinearColor::White,
			FLinearColor::Black,
			FLinearColor(0.5f, 0.5f, 0.5f),      // Gray
			FLinearColor(0.8f, 0.2f, 0.2f),      // Red
			FLinearColor(0.2f, 0.2f, 0.8f),      // Blue
			FLinearColor(0.2f, 0.6f, 0.2f),      // Green
			FLinearColor(0.9f, 0.9f, 0.2f),      // Yellow
			FLinearColor(0.9f, 0.5f, 0.1f),      // Orange
			FLinearColor(0.6f, 0.2f, 0.6f),      // Purple
			FLinearColor(0.9f, 0.4f, 0.6f),      // Pink
			FLinearColor(0.2f, 0.6f, 0.6f),      // Teal
			FLinearColor(0.4f, 0.2f, 0.1f)       // Brown
		};
		ColorPresets.Add(Preset);
	}
}

void UUWAvatarSubsystem::LoadSavedData()
{
	static const FString AvatarSlotName = TEXT("UWAvatar_0");
	static const int32 UserIndex = 0;

	if (!UGameplayStatics::DoesSaveGameExist(AvatarSlotName, UserIndex))
	{
		return;
	}

	USaveGame* LoadedSave = UGameplayStatics::LoadGameFromSlot(AvatarSlotName, UserIndex);
	UUWAvatarSaveGame* AvatarSave = Cast<UUWAvatarSaveGame>(LoadedSave);
	if (!AvatarSave)
	{
		return;
	}

	// Restore owned items
	OwnedItems = AvatarSave->OwnedItems;

	// Restore saved avatar configurations
	SavedAvatars = AvatarSave->SavedAvatars;

	// Restore current avatar (if one was set)
	if (!AvatarSave->CurrentAvatarID.IsEmpty())
	{
		for (const FUWAvatarConfiguration& Avatar : SavedAvatars)
		{
			if (Avatar.AvatarID == AvatarSave->CurrentAvatarID)
			{
				CurrentAvatar = Avatar;
				break;
			}
		}
	}

	// Restore outfits
	SavedOutfits = AvatarSave->SavedOutfits;

	UE_LOG(LogTemp, Log, TEXT("UWAvatarSubsystem: Loaded %d owned items, %d avatars, %d outfits"),
		OwnedItems.Num(), SavedAvatars.Num(), SavedOutfits.Num());
}

void UUWAvatarSubsystem::SaveData()
{
	static const FString AvatarSlotName = TEXT("UWAvatar_0");
	static const int32 UserIndex = 0;

	UUWAvatarSaveGame* AvatarSave = Cast<UUWAvatarSaveGame>(
		UGameplayStatics::CreateSaveGameObject(UUWAvatarSaveGame::StaticClass()));
	if (!AvatarSave)
	{
		return;
	}

	AvatarSave->OwnedItems = OwnedItems;
	AvatarSave->SavedAvatars = SavedAvatars;
	AvatarSave->CurrentAvatarID = CurrentAvatar.AvatarID;
	AvatarSave->SavedOutfits = SavedOutfits;

	UGameplayStatics::SaveGameToSlot(AvatarSave, AvatarSlotName, UserIndex);
}

// ---------------------------------------------------------------------------
// IUWModuleSaveable — central save pipeline integration
// ---------------------------------------------------------------------------

void UUWAvatarSubsystem::WriteSaveData(FMemoryWriter& Ar)
{
	// Serialize owned items
	Ar << OwnedItems;

	// Serialize current avatar ID
	FString CurrentID = CurrentAvatar.AvatarID;
	Ar << CurrentID;

	// Serialize saved avatar count and their IDs + display names
	int32 AvatarCount = SavedAvatars.Num();
	Ar << AvatarCount;
	for (const FUWAvatarConfiguration& Avatar : SavedAvatars)
	{
		FString ID = Avatar.AvatarID;
		FString Name = Avatar.DisplayName;
		Ar << ID << Name;
	}

	// Serialize saved outfit count and their IDs
	int32 OutfitCount = SavedOutfits.Num();
	Ar << OutfitCount;
	for (const FUWAvatarOutfit& Outfit : SavedOutfits)
	{
		FString ID = Outfit.OutfitID;
		FString Name = Outfit.OutfitName;
		Ar << ID << Name;
	}
}

void UUWAvatarSubsystem::ReadSaveData(FMemoryReader& Ar)
{
	// Deserialize owned items
	Ar << OwnedItems;

	// Deserialize current avatar ID and find the matching avatar
	FString CurrentID;
	Ar << CurrentID;

	// Deserialize saved avatar count (metadata only — full configs come from the avatar-specific slot)
	int32 AvatarCount = 0;
	Ar << AvatarCount;
	for (int32 i = 0; i < AvatarCount; ++i)
	{
		FString ID, Name;
		Ar << ID << Name;
	}

	// Deserialize saved outfit count (metadata only)
	int32 OutfitCount = 0;
	Ar << OutfitCount;
	for (int32 i = 0; i < OutfitCount; ++i)
	{
		FString ID, Name;
		Ar << ID << Name;
	}

	// Reload full avatar/outfit data from the dedicated avatar save slot
	// to get the complete FUWAvatarConfiguration structs including meshes, proportions, etc.
	LoadSavedData();

	// If the central save specified a current avatar, apply it
	if (!CurrentID.IsEmpty())
	{
		for (const FUWAvatarConfiguration& Avatar : SavedAvatars)
		{
			if (Avatar.AvatarID == CurrentID)
			{
				CurrentAvatar = Avatar;
				break;
			}
		}
	}
}
