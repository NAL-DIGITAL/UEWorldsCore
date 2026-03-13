// Copyright NALWorlds Team. All Rights Reserved.

#include "Avatar/UWAvatarComponent.h"
#include "Avatar/UWAvatarSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"

UUWAvatarComponent::UUWAvatarComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWAvatarComponent::BeginPlay()
{
	Super::BeginPlay();

	// Find the master mesh component
	MasterMeshComponent = FindMasterMeshComponent();

	// Apply initial configuration
	ApplyConfiguration();
}

void UUWAvatarComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWAvatarComponent, AvatarConfiguration);
}

void UUWAvatarComponent::SetAvatarConfiguration(const FUWAvatarConfiguration& Configuration)
{
	AvatarConfiguration = Configuration;
	AvatarConfiguration.ModifiedAt = FDateTime::Now();

	ApplyConfiguration();
	OnAvatarConfigurationChanged.Broadcast();
}

void UUWAvatarComponent::ResetToDefault()
{
	AvatarConfiguration = FUWAvatarConfiguration();
	ClearAllEquipped();
	ApplyConfiguration();
	OnAvatarConfigurationChanged.Broadcast();
}

bool UUWAvatarComponent::EquipItem(const FUWAvatarItem& Item, FLinearColor PrimaryColor, FLinearColor SecondaryColor)
{
	// Create equipped item entry
	FUWEquippedAvatarItem EquippedItem;
	EquippedItem.ItemID = Item.ItemID;
	EquippedItem.PrimaryColor = Item.bSupportsColor ? PrimaryColor : Item.DefaultColor;
	EquippedItem.SecondaryColor = Item.bSupportsSecondaryColor ? SecondaryColor : FLinearColor::White;

	// Remove existing item in this slot if any
	AvatarConfiguration.EquippedItems.RemoveAll([&Item](const FUWEquippedSlotItem& SlotItem) {
		return SlotItem.Slot == Item.Slot;
	});

	// Add to configuration
	AvatarConfiguration.EquippedItems.Add(FUWEquippedSlotItem(Item.Slot, EquippedItem));
	AvatarConfiguration.ModifiedAt = FDateTime::Now();

	// Update the mesh
	UpdateSlotMesh(Item.Slot, EquippedItem);

	// Apply hidden slots
	ApplyHiddenSlots();

	OnAvatarItemEquipped.Broadcast(Item.Slot, EquippedItem);
	OnAvatarConfigurationChanged.Broadcast();

	return true;
}

bool UUWAvatarComponent::EquipItemByID(FName ItemID, FLinearColor PrimaryColor, FLinearColor SecondaryColor)
{
	FUWAvatarItem Item;
	if (!GetItemDefinition(ItemID, Item))
	{
		return false;
	}

	return EquipItem(Item, PrimaryColor, SecondaryColor);
}

void UUWAvatarComponent::UnequipSlot(EUWAvatarSlot Slot)
{
	// Check if slot is equipped
	int32 FoundIndex = AvatarConfiguration.EquippedItems.IndexOfByPredicate([Slot](const FUWEquippedSlotItem& SlotItem) {
		return SlotItem.Slot == Slot;
	});

	if (FoundIndex == INDEX_NONE)
	{
		return;
	}

	AvatarConfiguration.EquippedItems.RemoveAt(FoundIndex);
	AvatarConfiguration.ModifiedAt = FDateTime::Now();

	RemoveSlotMesh(Slot);

	// Re-apply hidden slots
	ApplyHiddenSlots();

	OnAvatarItemUnequipped.Broadcast(Slot);
	OnAvatarConfigurationChanged.Broadcast();
}

bool UUWAvatarComponent::GetEquippedItem(EUWAvatarSlot Slot, FUWEquippedAvatarItem& OutItem) const
{
	const FUWEquippedSlotItem* Found = AvatarConfiguration.EquippedItems.FindByPredicate([Slot](const FUWEquippedSlotItem& SlotItem) {
		return SlotItem.Slot == Slot;
	});

	if (Found)
	{
		OutItem = Found->Item;
		return true;
	}
	return false;
}

bool UUWAvatarComponent::IsSlotEquipped(EUWAvatarSlot Slot) const
{
	return AvatarConfiguration.EquippedItems.ContainsByPredicate([Slot](const FUWEquippedSlotItem& SlotItem) {
		return SlotItem.Slot == Slot;
	});
}

void UUWAvatarComponent::ClearAllEquipped()
{
	for (const FUWEquippedSlotItem& SlotItem : AvatarConfiguration.EquippedItems)
	{
		RemoveSlotMesh(SlotItem.Slot);
	}

	AvatarConfiguration.EquippedItems.Empty();
	AvatarConfiguration.ModifiedAt = FDateTime::Now();

	OnAvatarConfigurationChanged.Broadcast();
}

void UUWAvatarComponent::SetItemColor(EUWAvatarSlot Slot, FLinearColor PrimaryColor, FLinearColor SecondaryColor)
{
	FUWEquippedSlotItem* Found = AvatarConfiguration.EquippedItems.FindByPredicate([Slot](const FUWEquippedSlotItem& SlotItem) {
		return SlotItem.Slot == Slot;
	});

	if (Found)
	{
		Found->Item.PrimaryColor = PrimaryColor;
		Found->Item.SecondaryColor = SecondaryColor;

		UpdateSlotMaterial(Slot, Found->Item);
		OnAvatarConfigurationChanged.Broadcast();
	}
}

void UUWAvatarComponent::SetBodyProportions(const FUWBodyProportions& Proportions)
{
	AvatarConfiguration.BodyProportions = Proportions;
	ApplyBodyProportions();
	OnAvatarConfigurationChanged.Broadcast();
}

void UUWAvatarComponent::SetFaceCustomization(const FUWFaceCustomization& FaceCustomization)
{
	AvatarConfiguration.FaceCustomization = FaceCustomization;
	ApplyFaceCustomization();
	OnAvatarConfigurationChanged.Broadcast();
}

void UUWAvatarComponent::SetSkinColor(FLinearColor Color)
{
	AvatarConfiguration.FaceCustomization.SkinColor = Color;
	ApplyFaceCustomization();
	OnAvatarConfigurationChanged.Broadcast();
}

void UUWAvatarComponent::SetEyeColor(FLinearColor Color)
{
	AvatarConfiguration.FaceCustomization.EyeColor = Color;
	ApplyFaceCustomization();
	OnAvatarConfigurationChanged.Broadcast();
}

void UUWAvatarComponent::SetHairColor(FLinearColor Color)
{
	AvatarConfiguration.FaceCustomization.HairColor = Color;

	// Update hair item material if equipped
	FUWEquippedSlotItem* HairSlotItem = AvatarConfiguration.EquippedItems.FindByPredicate([](const FUWEquippedSlotItem& SlotItem) {
		return SlotItem.Slot == EUWAvatarSlot::Hair;
	});

	if (HairSlotItem)
	{
		HairSlotItem->Item.PrimaryColor = Color;
		UpdateSlotMaterial(EUWAvatarSlot::Hair, HairSlotItem->Item);
	}

	OnAvatarConfigurationChanged.Broadcast();
}

void UUWAvatarComponent::SetMorphTarget(FName MorphName, float Value)
{
	// Find existing morph target or add new one
	FUWNameFloatPair* Existing = AvatarConfiguration.FaceCustomization.MorphTargets.FindByPredicate([MorphName](const FUWNameFloatPair& Pair) {
		return Pair.Name == MorphName;
	});

	if (Existing)
	{
		Existing->Value = FMath::Clamp(Value, 0.0f, 1.0f);
	}
	else
	{
		AvatarConfiguration.FaceCustomization.MorphTargets.Add(FUWNameFloatPair(MorphName, FMath::Clamp(Value, 0.0f, 1.0f)));
	}

	if (MasterMeshComponent.IsValid())
	{
		MasterMeshComponent->SetMorphTarget(MorphName, Value);
	}
}

FUWAvatarOutfit UUWAvatarComponent::SaveAsOutfit(const FString& OutfitName)
{
	FUWAvatarOutfit Outfit;
	Outfit.OutfitID = FGuid::NewGuid().ToString();
	Outfit.OutfitName = OutfitName;

	// Convert TArray<FUWEquippedSlotItem> to TMap<EUWAvatarSlot, FUWEquippedAvatarItem>
	for (const FUWEquippedSlotItem& SlotItem : AvatarConfiguration.EquippedItems)
	{
		Outfit.EquippedItems.Add(SlotItem.Slot, SlotItem.Item);
	}

	Outfit.CreatedAt = FDateTime::Now();

	return Outfit;
}

bool UUWAvatarComponent::ApplyOutfit(const FUWAvatarOutfit& Outfit)
{
	// Clear current equipment
	ClearAllEquipped();

	// Apply outfit items (Outfit still uses TMap)
	for (const auto& Pair : Outfit.EquippedItems)
	{
		FUWAvatarItem ItemDef;
		if (GetItemDefinition(Pair.Value.ItemID, ItemDef))
		{
			EquipItem(ItemDef, Pair.Value.PrimaryColor, Pair.Value.SecondaryColor);
		}
	}

	return true;
}

void UUWAvatarComponent::SetAvatarVisible(bool bVisible)
{
	bIsVisible = bVisible;

	for (auto& Pair : SlotMeshComponents)
	{
		if (Pair.Value)
		{
			Pair.Value->SetVisibility(bVisible);
		}
	}

	if (MasterMeshComponent.IsValid())
	{
		MasterMeshComponent->SetVisibility(bVisible);
	}
}

void UUWAvatarComponent::SetSlotVisible(EUWAvatarSlot Slot, bool bVisible)
{
	SlotVisibility.Add(Slot, bVisible);

	if (UMeshComponent** MeshComp = SlotMeshComponents.Find(Slot))
	{
		if (*MeshComp)
		{
			(*MeshComp)->SetVisibility(bVisible && bIsVisible);
		}
	}
}

void UUWAvatarComponent::OnRep_AvatarConfiguration()
{
	ApplyConfiguration();
	OnAvatarLoaded.Broadcast();
}

void UUWAvatarComponent::ApplyConfiguration()
{
	// Apply body proportions
	ApplyBodyProportions();

	// Apply face customization
	ApplyFaceCustomization();

	// Apply all equipped items
	for (const FUWEquippedSlotItem& SlotItem : AvatarConfiguration.EquippedItems)
	{
		UpdateSlotMesh(SlotItem.Slot, SlotItem.Item);
	}

	// Apply hidden slots
	ApplyHiddenSlots();
}

void UUWAvatarComponent::ApplyBodyProportions()
{
	if (!MasterMeshComponent.IsValid())
	{
		return;
	}

	const FUWBodyProportions& Props = AvatarConfiguration.BodyProportions;

	// Apply scale to skeleton bones
	// This is a simplified implementation - in production you'd want proper bone transforms
	FVector Scale(1.0f, 1.0f, Props.Height);
	MasterMeshComponent->SetRelativeScale3D(Scale);

	// Apply morph targets for body type if available
	MasterMeshComponent->SetMorphTarget(FName("MuscleDefinition"), Props.MuscleDefinition);
	MasterMeshComponent->SetMorphTarget(FName("BodyFat"), Props.BodyFat);
}

void UUWAvatarComponent::ApplyFaceCustomization()
{
	if (!MasterMeshComponent.IsValid())
	{
		return;
	}

	const FUWFaceCustomization& Face = AvatarConfiguration.FaceCustomization;

	// Apply face morph targets
	for (const auto& Pair : Face.MorphTargets)
	{
		MasterMeshComponent->SetMorphTarget(Pair.Name, Pair.Value);
	}

	// Apply face colors through material parameters
	for (int32 i = 0; i < MasterMeshComponent->GetNumMaterials(); i++)
	{
		UMaterialInterface* Material = MasterMeshComponent->GetMaterial(i);
		if (!Material)
		{
			continue;
		}

		UMaterialInstanceDynamic* DynMaterial = Cast<UMaterialInstanceDynamic>(Material);
		if (!DynMaterial)
		{
			DynMaterial = MasterMeshComponent->CreateDynamicMaterialInstance(i);
		}

		if (DynMaterial)
		{
			DynMaterial->SetVectorParameterValue(FName("SkinColor"), Face.SkinColor);
			DynMaterial->SetVectorParameterValue(FName("EyeColor"), Face.EyeColor);
			DynMaterial->SetVectorParameterValue(FName("LipColor"), Face.LipColor);
			DynMaterial->SetVectorParameterValue(FName("BlushColor"), Face.BlushColor);
			DynMaterial->SetScalarParameterValue(FName("FrecklesIntensity"), Face.FrecklesIntensity);
		}
	}
}

void UUWAvatarComponent::UpdateSlotMesh(EUWAvatarSlot Slot, const FUWEquippedAvatarItem& EquippedItem)
{
	// Remove existing mesh for this slot
	RemoveSlotMesh(Slot);

	// Get item definition
	FUWAvatarItem ItemDef;
	if (!GetItemDefinition(EquippedItem.ItemID, ItemDef))
	{
		return;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	UMeshComponent* NewMeshComp = nullptr;

	// Create appropriate mesh component
	if (!ItemDef.SkeletalMesh.IsNull())
	{
		USkeletalMeshComponent* SkelMeshComp = NewObject<USkeletalMeshComponent>(Owner);
		if (SkelMeshComp)
		{
			USkeletalMesh* LoadedMesh = ItemDef.SkeletalMesh.LoadSynchronous();
			if (LoadedMesh)
			{
				SkelMeshComp->SetSkeletalMesh(LoadedMesh);

				// Set up leader pose if we have a master mesh
				if (MasterMeshComponent.IsValid())
				{
					SkelMeshComp->SetLeaderPoseComponent(MasterMeshComponent.Get());
				}
			}

			NewMeshComp = SkelMeshComp;
		}
	}
	else if (!ItemDef.StaticMesh.IsNull())
	{
		UStaticMeshComponent* StaticMeshComp = NewObject<UStaticMeshComponent>(Owner);
		if (StaticMeshComp)
		{
			UStaticMesh* LoadedMesh = ItemDef.StaticMesh.LoadSynchronous();
			if (LoadedMesh)
			{
				StaticMeshComp->SetStaticMesh(LoadedMesh);
			}

			NewMeshComp = StaticMeshComp;
		}
	}

	if (!NewMeshComp)
	{
		return;
	}

	// Attach to socket if specified
	if (!ItemDef.AttachSocket.IsNone() && MasterMeshComponent.IsValid())
	{
		NewMeshComp->AttachToComponent(MasterMeshComponent.Get(), FAttachmentTransformRules::SnapToTargetIncludingScale, ItemDef.AttachSocket);
		NewMeshComp->SetRelativeTransform(ItemDef.AttachOffset);
	}
	else
	{
		NewMeshComp->AttachToComponent(Owner->GetRootComponent(), FAttachmentTransformRules::SnapToTargetIncludingScale);
	}

	NewMeshComp->RegisterComponent();

	// Store reference
	SlotMeshComponents.Add(Slot, NewMeshComp);

	// Apply material/colors
	UpdateSlotMaterial(Slot, EquippedItem);

	// Apply visibility
	bool bSlotVisible = true;
	if (const bool* Visible = SlotVisibility.Find(Slot))
	{
		bSlotVisible = *Visible;
	}
	NewMeshComp->SetVisibility(bSlotVisible && bIsVisible);
}

void UUWAvatarComponent::RemoveSlotMesh(EUWAvatarSlot Slot)
{
	if (UMeshComponent** MeshComp = SlotMeshComponents.Find(Slot))
	{
		if (*MeshComp)
		{
			(*MeshComp)->DestroyComponent();
		}
		SlotMeshComponents.Remove(Slot);
	}

	if (SlotMaterials.Contains(Slot))
	{
		SlotMaterials.Remove(Slot);
	}
}

void UUWAvatarComponent::UpdateSlotMaterial(EUWAvatarSlot Slot, const FUWEquippedAvatarItem& EquippedItem)
{
	UMeshComponent** MeshComp = SlotMeshComponents.Find(Slot);
	if (!MeshComp || !*MeshComp)
	{
		return;
	}

	FUWAvatarItem ItemDef;
	if (!GetItemDefinition(EquippedItem.ItemID, ItemDef))
	{
		return;
	}

	// Apply material override if specified
	if (!ItemDef.Material.IsNull())
	{
		UMaterialInterface* LoadedMaterial = ItemDef.Material.LoadSynchronous();
		if (LoadedMaterial)
		{
			UMaterialInstanceDynamic* DynMaterial = UMaterialInstanceDynamic::Create(LoadedMaterial, this);
			if (DynMaterial)
			{
				// Set color parameters
				DynMaterial->SetVectorParameterValue(FName("PrimaryColor"), EquippedItem.PrimaryColor);
				DynMaterial->SetVectorParameterValue(FName("SecondaryColor"), EquippedItem.SecondaryColor);

				// Apply custom parameters
				for (const auto& Pair : EquippedItem.CustomParameters)
				{
					DynMaterial->SetScalarParameterValue(Pair.Name, Pair.Value);
				}

				(*MeshComp)->SetMaterial(0, DynMaterial);
				SlotMaterials.Add(Slot, DynMaterial);
			}
		}
	}
	else if (ItemDef.bSupportsColor)
	{
		// Create dynamic material from existing
		for (int32 i = 0; i < (*MeshComp)->GetNumMaterials(); i++)
		{
			UMaterialInterface* BaseMaterial = (*MeshComp)->GetMaterial(i);
			if (BaseMaterial)
			{
				UMaterialInstanceDynamic* DynMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
				if (DynMaterial)
				{
					DynMaterial->SetVectorParameterValue(FName("PrimaryColor"), EquippedItem.PrimaryColor);
					DynMaterial->SetVectorParameterValue(FName("SecondaryColor"), EquippedItem.SecondaryColor);

					(*MeshComp)->SetMaterial(i, DynMaterial);

					if (i == 0)
					{
						SlotMaterials.Add(Slot, DynMaterial);
					}
				}
			}
		}
	}
}

bool UUWAvatarComponent::GetItemDefinition(FName ItemID, FUWAvatarItem& OutItem) const
{
	// Get from avatar subsystem
	if (UGameInstance* GI = GetWorld()->GetGameInstance())
	{
		if (UUWAvatarSubsystem* AvatarSubsystem = GI->GetSubsystem<UUWAvatarSubsystem>())
		{
			return AvatarSubsystem->GetAvatarItem(ItemID, OutItem);
		}
	}

	return false;
}

USkeletalMeshComponent* UUWAvatarComponent::FindMasterMeshComponent() const
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return nullptr;
	}

	// Try to find skeletal mesh component on owner
	return Owner->FindComponentByClass<USkeletalMeshComponent>();
}

void UUWAvatarComponent::ApplyHiddenSlots()
{
	// First, show all slots
	for (auto& Pair : SlotMeshComponents)
	{
		if (Pair.Value)
		{
			bool bSlotVisible = true;
			if (const bool* Visible = SlotVisibility.Find(Pair.Key))
			{
				bSlotVisible = *Visible;
			}
			Pair.Value->SetVisibility(bSlotVisible && bIsVisible);
		}
	}

	// Then, hide slots based on equipped items
	for (const FUWEquippedSlotItem& SlotItem : AvatarConfiguration.EquippedItems)
	{
		FUWAvatarItem ItemDef;
		if (GetItemDefinition(SlotItem.Item.ItemID, ItemDef))
		{
			for (EUWAvatarSlot HiddenSlot : ItemDef.HidesSlots)
			{
				if (UMeshComponent** MeshComp = SlotMeshComponents.Find(HiddenSlot))
				{
					if (*MeshComp)
					{
						(*MeshComp)->SetVisibility(false);
					}
				}
			}
		}
	}
}
