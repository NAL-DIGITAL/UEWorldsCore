// Copyright NALWorlds Team. All Rights Reserved.

#include "Bridges/UWEquipmentVisualBridge.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWItem.h"
#include "Character/UWCharacter.h"

TMap<FGameplayTag, FName> UUWEquipmentVisualBridge::SlotTagToALSXTName;
bool UUWEquipmentVisualBridge::bMapInitialized = false;

UUWEquipmentVisualBridge::UUWEquipmentVisualBridge()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWEquipmentVisualBridge::InitializeSlotMap()
{
	if (bMapInitialized) return;

	// UW slot tag -> ALSXT mesh component name
	SlotTagToALSXTName.Add(FGameplayTag::RequestGameplayTag(FName("UW.Equipment.Slot.Head")), FName("Headwear"));
	SlotTagToALSXTName.Add(FGameplayTag::RequestGameplayTag(FName("UW.Equipment.Slot.Face")), FName("Facewear"));
	SlotTagToALSXTName.Add(FGameplayTag::RequestGameplayTag(FName("UW.Equipment.Slot.Chest")), FName("Top"));
	SlotTagToALSXTName.Add(FGameplayTag::RequestGameplayTag(FName("UW.Equipment.Slot.Legs")), FName("Bottom"));
	SlotTagToALSXTName.Add(FGameplayTag::RequestGameplayTag(FName("UW.Equipment.Slot.Feet")), FName("Footwear"));
	SlotTagToALSXTName.Add(FGameplayTag::RequestGameplayTag(FName("UW.Equipment.Slot.Hands")), FName("Gloves"));
	SlotTagToALSXTName.Add(FGameplayTag::RequestGameplayTag(FName("UW.Equipment.Slot.Back")), FName("BackpackOne"));
	SlotTagToALSXTName.Add(FGameplayTag::RequestGameplayTag(FName("UW.Equipment.Slot.Eyes")), FName("Eyewear"));
	SlotTagToALSXTName.Add(FGameplayTag::RequestGameplayTag(FName("UW.Equipment.Slot.Ears")), FName("Earwear"));
	SlotTagToALSXTName.Add(FGameplayTag::RequestGameplayTag(FName("UW.Equipment.Slot.ChestOuter")), FName("TopJacket"));
	SlotTagToALSXTName.Add(FGameplayTag::RequestGameplayTag(FName("UW.Equipment.Slot.ChestVest")), FName("TopVest"));
	// Weapon slots -> NAME_None (handled via bone-attach, not mesh slots)
	SlotTagToALSXTName.Add(FGameplayTag::RequestGameplayTag(FName("UW.Equipment.Slot.Weapon.Primary")), NAME_None);
	SlotTagToALSXTName.Add(FGameplayTag::RequestGameplayTag(FName("UW.Equipment.Slot.Weapon.Secondary")), NAME_None);

	bMapInitialized = true;
}

FName UUWEquipmentVisualBridge::GetALSXTSlotName(const FGameplayTag& SlotTag)
{
	InitializeSlotMap();
	if (const FName* Found = SlotTagToALSXTName.Find(SlotTag))
	{
		return *Found;
	}
	return NAME_None;
}

void UUWEquipmentVisualBridge::BeginPlay()
{
	Super::BeginPlay();
	InitializeSlotMap();

	AActor* Owner = GetOwner();
	if (!Owner) return;

	if (UUWInventoryComponent* Inventory = Owner->FindComponentByClass<UUWInventoryComponent>())
	{
		Inventory->OnItemEquipped.AddDynamic(this, &ThisClass::OnItemEquipped);
	}
}

void UUWEquipmentVisualBridge::OnItemEquipped(UUWInventoryComponent* Inventory, UUWItem* Item,
	FGameplayTag SlotTag, bool bEquipped)
{
	if (!Item) return;

	// Check VRM mode -- skip mesh slot assignment, equipment is visual-only via bone-attach
	if (AUWCharacter* Character = Cast<AUWCharacter>(GetOwner()))
	{
		if (Character->MeshMode == EUWCharacterMeshMode::VRM)
		{
			return; // VRM mode: no ALSXT mesh slots to set
		}
	}

	FName ALSXTSlotName = GetALSXTSlotName(SlotTag);
	if (ALSXTSlotName == NAME_None)
	{
		return; // Weapon slots handled by existing weapon attach system
	}

	if (bEquipped)
	{
		USkeletalMesh* Mesh = Item->EquipmentMesh.LoadSynchronous();
		SetSlotMesh(ALSXTSlotName, Mesh);
	}
	else
	{
		ClearSlotMesh(ALSXTSlotName);
	}
}

void UUWEquipmentVisualBridge::SetSlotMesh(const FName& SlotName, USkeletalMesh* Mesh)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Mesh) return;

	// Find ALSXT mesh component by name (e.g., "Headwear", "Top")
	TArray<UActorComponent*> Components;
	Owner->GetComponents(USkeletalMeshComponent::StaticClass(), Components);
	for (UActorComponent* Comp : Components)
	{
		if (Comp->GetFName() == SlotName)
		{
			if (USkeletalMeshComponent* SMC = Cast<USkeletalMeshComponent>(Comp))
			{
				SMC->SetSkeletalMesh(Mesh);
				return;
			}
		}
	}
}

void UUWEquipmentVisualBridge::ClearSlotMesh(const FName& SlotName)
{
	AActor* Owner = GetOwner();
	if (!Owner) return;

	TArray<UActorComponent*> Components;
	Owner->GetComponents(USkeletalMeshComponent::StaticClass(), Components);
	for (UActorComponent* Comp : Components)
	{
		if (Comp->GetFName() == SlotName)
		{
			if (USkeletalMeshComponent* SMC = Cast<USkeletalMeshComponent>(Comp))
			{
				SMC->SetSkeletalMesh(nullptr);
				return;
			}
		}
	}
}
