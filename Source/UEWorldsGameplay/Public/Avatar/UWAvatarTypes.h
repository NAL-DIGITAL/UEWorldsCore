// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWAvatarTypes.generated.h"

// Avatar slot types
UENUM(BlueprintType)
enum class EUWAvatarSlot : uint8
{
	FullBody,       // Full body costume/avatar
	Head,           // Head shape/model
	Hair,           // Hair style
	Face,           // Face customization
	Eyes,           // Eye style
	Eyebrows,       // Eyebrow style
	Ears,           // Ear type
	Nose,           // Nose shape
	Mouth,          // Mouth/lips
	FacialHair,     // Beard, mustache
	Body,           // Body shape
	Skin,           // Skin texture/material
	Top,            // Shirt, jacket
	Bottom,         // Pants, skirt
	Shoes,          // Footwear
	Gloves,         // Hand wear
	Hat,            // Headwear
	Glasses,        // Eyewear
	Earrings,       // Ear accessories
	Necklace,       // Neck accessories
	BackAccessory,  // Wings, backpack, cape
	HandAccessory,  // Held items, bracelets
	FaceAccessory,  // Face paint, masks
	Tail,           // Tail (for applicable avatars)
	Effect          // Particle effects, auras
};

// Avatar item rarity
UENUM(BlueprintType)
enum class EUWAvatarItemRarity : uint8
{
	Common,
	Uncommon,
	Rare,
	Epic,
	Legendary,
	Exclusive,  // Event/limited items
	Premium     // Purchased items
};

// Body type
UENUM(BlueprintType)
enum class EUWBodyType : uint8
{
	Default,
	Slim,
	Athletic,
	Large,
	Short,
	Tall,
	Custom
};

// Name-Float pair for replicated morph targets and custom parameters (TMap not supported in replication)
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWNameFloatPair
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	float Value = 0.0f;

	FUWNameFloatPair() {}
	FUWNameFloatPair(FName InName, float InValue) : Name(InName), Value(InValue) {}
};

// Avatar item definition
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWAvatarItem
{
	GENERATED_BODY()

	// Unique item ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FName ItemID;

	// Display name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FText DisplayName;

	// Description
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FText Description;

	// Slot this item goes in
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	EUWAvatarSlot Slot = EUWAvatarSlot::Top;

	// Rarity
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	EUWAvatarItemRarity Rarity = EUWAvatarItemRarity::Common;

	// Skeletal mesh (for wearables)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TSoftObjectPtr<USkeletalMesh> SkeletalMesh;

	// Static mesh (for accessories)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TSoftObjectPtr<UStaticMesh> StaticMesh;

	// Material override
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TSoftObjectPtr<UMaterialInterface> Material;

	// Thumbnail
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TSoftObjectPtr<UTexture2D> Thumbnail;

	// Attach socket (for accessories)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FName AttachSocket;

	// Attach offset
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FTransform AttachOffset;

	// Supports color customization
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	bool bSupportsColor = false;

	// Default color
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FLinearColor DefaultColor = FLinearColor::White;

	// Secondary color (for multi-color items)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	bool bSupportsSecondaryColor = false;

	// Tags for filtering
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FGameplayTagContainer Tags;

	// Is this a default/free item
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	bool bIsDefault = false;

	// Price in premium currency (0 = free)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	int32 PremiumPrice = 0;

	// Price in regular currency
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	int32 Price = 0;

	// Required level to unlock
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	int32 RequiredLevel = 0;

	// Slots this item hides when equipped
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TArray<EUWAvatarSlot> HidesSlots;

	// Animation blueprint override
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TSoftClassPtr<UAnimInstance> AnimBlueprintOverride;
};

// Equipped item with customization
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWEquippedAvatarItem
{
	GENERATED_BODY()

	// Item ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FName ItemID;

	// Primary color override
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FLinearColor PrimaryColor = FLinearColor::White;

	// Secondary color override
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FLinearColor SecondaryColor = FLinearColor::White;

	// Custom parameters (for advanced customization) - using TArray for replication support
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TArray<FUWNameFloatPair> CustomParameters;
};

// Color preset
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWColorPreset
{
	GENERATED_BODY()

	// Preset name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FName PresetID;

	// Display name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FText DisplayName;

	// Colors in preset
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TArray<FLinearColor> Colors;
};

// Body proportions
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWBodyProportions
{
	GENERATED_BODY()

	// Base body type
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar", meta = (ClampMin = "0.5", ClampMax = "1.5"))
	EUWBodyType BodyType = EUWBodyType::Default;

	// Height multiplier
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar", meta = (ClampMin = "0.5", ClampMax = "1.5"))
	float Height = 1.0f;

	// Head size
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar", meta = (ClampMin = "0.5", ClampMax = "1.5"))
	float HeadSize = 1.0f;

	// Torso length
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar", meta = (ClampMin = "0.5", ClampMax = "1.5"))
	float TorsoLength = 1.0f;

	// Arm length
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar", meta = (ClampMin = "0.5", ClampMax = "1.5"))
	float ArmLength = 1.0f;

	// Leg length
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar", meta = (ClampMin = "0.5", ClampMax = "1.5"))
	float LegLength = 1.0f;

	// Shoulder width
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar", meta = (ClampMin = "0.5", ClampMax = "1.5"))
	float ShoulderWidth = 1.0f;

	// Hip width
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar", meta = (ClampMin = "0.5", ClampMax = "1.5"))
	float HipWidth = 1.0f;

	// Muscle definition
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MuscleDefinition = 0.5f;

	// Body fat
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BodyFat = 0.5f;
};

// Face customization
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWFaceCustomization
{
	GENERATED_BODY()

	// Face shape preset
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FName FacePreset;

	// Skin color
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FLinearColor SkinColor = FLinearColor(0.8f, 0.7f, 0.6f);

	// Eye color
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FLinearColor EyeColor = FLinearColor(0.4f, 0.2f, 0.1f);

	// Hair color
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FLinearColor HairColor = FLinearColor(0.1f, 0.05f, 0.02f);

	// Lip color
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FLinearColor LipColor = FLinearColor(0.7f, 0.4f, 0.4f);

	// Blush color/intensity
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FLinearColor BlushColor = FLinearColor(0.8f, 0.5f, 0.5f, 0.0f);

	// Freckles intensity
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FrecklesIntensity = 0.0f;

	// Face morph targets - using TArray for replication support
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TArray<FUWNameFloatPair> MorphTargets;
};

// Equipped item slot pair for replicated avatar configuration
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWEquippedSlotItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	EUWAvatarSlot Slot = EUWAvatarSlot::Top;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FUWEquippedAvatarItem Item;

	FUWEquippedSlotItem() {}
	FUWEquippedSlotItem(EUWAvatarSlot InSlot, const FUWEquippedAvatarItem& InItem) : Slot(InSlot), Item(InItem) {}
};

// Complete avatar configuration
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWAvatarConfiguration
{
	GENERATED_BODY()

	// Avatar name/ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FString AvatarID;

	// Display name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FString DisplayName;

	// Base avatar mesh (if using custom avatar)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TSoftObjectPtr<USkeletalMesh> BaseAvatarMesh;

	// Body proportions
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FUWBodyProportions BodyProportions;

	// Face customization
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FUWFaceCustomization FaceCustomization;

	// Equipped items by slot - using TArray for replication support
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TArray<FUWEquippedSlotItem> EquippedItems;

	// Creation timestamp
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FDateTime CreatedAt;

	// Last modified timestamp
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FDateTime ModifiedAt;

	// Is this avatar public/visible to others
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	bool bIsPublic = true;

	// Thumbnail image
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TSoftObjectPtr<UTexture2D> Thumbnail;

	FUWAvatarConfiguration()
		: CreatedAt(FDateTime::Now())
		, ModifiedAt(FDateTime::Now())
	{
	}
};

// Avatar outfit (saved combination of equipped items)
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWAvatarOutfit
{
	GENERATED_BODY()

	// Outfit ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FString OutfitID;

	// Outfit name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FString OutfitName;

	// Equipped items
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TMap<EUWAvatarSlot, FUWEquippedAvatarItem> EquippedItems;

	// Thumbnail
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TSoftObjectPtr<UTexture2D> Thumbnail;

	// Creation timestamp
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FDateTime CreatedAt;

	FUWAvatarOutfit() : CreatedAt(FDateTime::Now()) {}
};
