// Copyright NALWorlds Team. All Rights Reserved.

#include "Avatar/UWAvatarCustomizer.h"
#include "Avatar/UWAvatarTags.h"
#include "Avatar/UWAvatarComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "UWAvatar.h"

const FName UUWAvatarCustomizer::AvatarAccessoryTag = FName(TEXT("AvatarAccessory"));

// ─────────────────────────────────────────────────────────────────────────────
// ApplyProfile — orchestrator
// ─────────────────────────────────────────────────────────────────────────────

void UUWAvatarCustomizer::ApplyProfile(
	USkeletalMeshComponent* MeshComp,
	AActor* OwnerActor,
	const FUWAvatarProfile& Profile,
	const FUWAvatarImportMetadata& Metadata)
{
	if (!MeshComp)
	{
		UE_LOG(LogUWAvatar, Warning, TEXT("ApplyProfile: MeshComp is null"));
		return;
	}

	ApplyMaterials(MeshComp, Profile.MaterialOverrides, Metadata);
	ApplyMorphs(MeshComp, Profile.MorphOverrides);

	if (OwnerActor)
	{
		ApplyAccessories(OwnerActor, Profile.Accessories);
	}
}

// ─────────────────────────────────────────────────────────────────────────────
// ApplyMaterials — MToon color parameters via MIDs
// ─────────────────────────────────────────────────────────────────────────────

void UUWAvatarCustomizer::ApplyMaterials(
	USkeletalMeshComponent* MeshComp,
	const TArray<FUWAvatarMaterialOverride>& Overrides,
	const FUWAvatarImportMetadata& Metadata)
{
	if (!MeshComp)
	{
		UE_LOG(LogUWAvatar, Warning, TEXT("ApplyMaterials: MeshComp is null"));
		return;
	}

	static const FName Param_BaseColor(TEXT("mtoon_Color"));
	static const FName Param_ShadeColor(TEXT("mtoon_ShadeColor"));
	static const FName Param_RimColor(TEXT("mtoon_RimColor"));
	static const FName Param_OutlineColor(TEXT("mtoon_OutlineColor"));
	static const FName Param_OutlineWidth(TEXT("mtoon_OutlineWidth"));

	for (const FUWAvatarMaterialOverride& Override : Overrides)
	{
		const int32* SlotIndexPtr = Metadata.SlotToMaterialIndex.Find(Override.SlotTag);
		if (!SlotIndexPtr)
		{
			UE_LOG(LogUWAvatar, Warning,
				TEXT("ApplyMaterials: No material index for slot tag '%s'"),
				*Override.SlotTag.ToString());
			continue;
		}

		const int32 SlotIndex = *SlotIndexPtr;
		if (SlotIndex < 0 || SlotIndex >= MeshComp->GetNumMaterials())
		{
			UE_LOG(LogUWAvatar, Warning,
				TEXT("ApplyMaterials: Slot index %d out of range (mesh has %d materials)"),
				SlotIndex, MeshComp->GetNumMaterials());
			continue;
		}

		UMaterialInstanceDynamic* MID = GetOrCreateMID(MeshComp, SlotIndex);
		if (!MID)
		{
			UE_LOG(LogUWAvatar, Warning,
				TEXT("ApplyMaterials: Failed to create MID for slot %d"), SlotIndex);
			continue;
		}

		MID->SetVectorParameterValue(Param_BaseColor, Override.BaseColor);
		MID->SetVectorParameterValue(Param_ShadeColor, Override.ShadeColor);
		MID->SetVectorParameterValue(Param_RimColor, Override.RimColor);
		MID->SetVectorParameterValue(Param_OutlineColor, Override.OutlineColor);
		MID->SetScalarParameterValue(Param_OutlineWidth, Override.OutlineWidth);
	}
}

// ─────────────────────────────────────────────────────────────────────────────
// ApplyMorphs — morph target values
// ─────────────────────────────────────────────────────────────────────────────

void UUWAvatarCustomizer::ApplyMorphs(
	USkeletalMeshComponent* MeshComp,
	const TArray<FUWAvatarMorphOverride>& Overrides)
{
	if (!MeshComp)
	{
		UE_LOG(LogUWAvatar, Warning, TEXT("ApplyMorphs: MeshComp is null"));
		return;
	}

	for (const FUWAvatarMorphOverride& Override : Overrides)
	{
		MeshComp->SetMorphTarget(Override.MorphTargetName, Override.Value);
	}
}

// ─────────────────────────────────────────────────────────────────────────────
// ApplyAccessories — attach/detach child components on actor
// ─────────────────────────────────────────────────────────────────────────────

void UUWAvatarCustomizer::ApplyAccessories(
	AActor* OwnerActor,
	const TArray<FUWAvatarAccessory>& Accessories)
{
	if (!OwnerActor)
	{
		UE_LOG(LogUWAvatar, Warning, TEXT("ApplyAccessories: OwnerActor is null"));
		return;
	}

	// Collect existing accessory components for removal tracking
	TArray<UActorComponent*> ExistingAccessories;
	OwnerActor->GetComponents(ExistingAccessories);

	// Track which existing components matched a new accessory (keep them)
	TSet<UActorComponent*> Matched;

	// Build set of desired slot tags for quick lookup
	TSet<FGameplayTag> DesiredSlots;
	for (const FUWAvatarAccessory& Acc : Accessories)
	{
		DesiredSlots.Add(Acc.SlotTag);
	}

	// Remove stale accessories: components tagged as accessory whose slot is no longer desired
	for (UActorComponent* Comp : ExistingAccessories)
	{
		if (!Comp || !Comp->ComponentHasTag(AvatarAccessoryTag))
		{
			continue;
		}

		// Check if this component's slot tag is still desired
		bool bStillNeeded = false;
		for (const FUWAvatarAccessory& Acc : Accessories)
		{
			const FName SocketName = GetSocketForSlotTag(Acc.SlotTag);
			if (Comp->ComponentHasTag(*SocketName.ToString()))
			{
				bStillNeeded = true;
				Matched.Add(Comp);
				break;
			}
		}

		if (!bStillNeeded)
		{
			Comp->DestroyComponent();
		}
	}

	// Get the root skeletal mesh to attach to
	USkeletalMeshComponent* MeshComp = OwnerActor->FindComponentByClass<USkeletalMeshComponent>();
	if (!MeshComp)
	{
		UE_LOG(LogUWAvatar, Warning,
			TEXT("ApplyAccessories: No SkeletalMeshComponent on actor '%s'"),
			*OwnerActor->GetName());
		return;
	}

	// Spawn new components for accessories that weren't already matched
	for (const FUWAvatarAccessory& Acc : Accessories)
	{
		const FName SocketName = GetSocketForSlotTag(Acc.SlotTag);
		if (SocketName.IsNone())
		{
			UE_LOG(LogUWAvatar, Warning,
				TEXT("ApplyAccessories: Unknown slot tag '%s'"), *Acc.SlotTag.ToString());
			continue;
		}

		// Check if we already have a component for this slot
		bool bAlreadyExists = false;
		for (UActorComponent* Existing : Matched)
		{
			if (Existing && Existing->ComponentHasTag(*SocketName.ToString()))
			{
				bAlreadyExists = true;
				break;
			}
		}
		if (bAlreadyExists)
		{
			continue;
		}

		// Resolve the soft object pointer to a static mesh
		UStaticMesh* Mesh = nullptr;
		if (!Acc.Asset.IsNull())
		{
			UObject* Loaded = Acc.Asset.LoadSynchronous();
			Mesh = Cast<UStaticMesh>(Loaded);
		}

		// Create the component even if mesh is null (placeholder slot)
		UStaticMeshComponent* NewComp = NewObject<UStaticMeshComponent>(
			OwnerActor, NAME_None, RF_Transient);
		if (!NewComp)
		{
			continue;
		}

		if (Mesh)
		{
			NewComp->SetStaticMesh(Mesh);
		}

		NewComp->SetRelativeTransform(Acc.AttachOffset);
		NewComp->ComponentTags.Add(AvatarAccessoryTag);
		NewComp->ComponentTags.Add(*SocketName.ToString());
		NewComp->AttachToComponent(MeshComp, FAttachmentTransformRules::KeepRelativeTransform, SocketName);
		NewComp->RegisterComponent();
	}
}

// ─────────────────────────────────────────────────────────────────────────────
// ApplyProfileToAvatarComponent — bridge to UUWAvatarComponent
// ─────────────────────────────────────────────────────────────────────────────

void UUWAvatarCustomizer::ApplyProfileToAvatarComponent(
	UUWAvatarComponent* AvatarComp,
	const FUWAvatarProfile& Profile)
{
	if (!AvatarComp)
	{
		UE_LOG(LogUWAvatar, Warning, TEXT("ApplyProfileToAvatarComponent: AvatarComp is null"));
		return;
	}

	// Bridge material overrides to UUWAvatarComponent color setters
	for (const FUWAvatarMaterialOverride& Override : Profile.MaterialOverrides)
	{
		if (Override.SlotTag == UWTags::Avatar_Slot_Skin.GetTag())
		{
			AvatarComp->SetSkinColor(Override.BaseColor);
		}
		else if (Override.SlotTag == UWTags::Avatar_Slot_Hair.GetTag())
		{
			AvatarComp->SetHairColor(Override.BaseColor);
		}
		else if (Override.SlotTag == UWTags::Avatar_Slot_Eyes.GetTag())
		{
			AvatarComp->SetEyeColor(Override.BaseColor);
		}
	}

	// Bridge morph overrides
	for (const FUWAvatarMorphOverride& MorphOverride : Profile.MorphOverrides)
	{
		AvatarComp->SetMorphTarget(MorphOverride.MorphTargetName, MorphOverride.Value);
	}
}

// ─────────────────────────────────────────────────────────────────────────────
// GetOrCreateMID — lazily create dynamic material instances
// ─────────────────────────────────────────────────────────────────────────────

UMaterialInstanceDynamic* UUWAvatarCustomizer::GetOrCreateMID(
	USkeletalMeshComponent* MeshComp, int32 SlotIndex)
{
	if (!MeshComp || SlotIndex < 0 || SlotIndex >= MeshComp->GetNumMaterials())
	{
		return nullptr;
	}

	UMaterialInterface* CurrentMat = MeshComp->GetMaterial(SlotIndex);
	if (!CurrentMat)
	{
		return nullptr;
	}

	// If it's already a MID, reuse it
	UMaterialInstanceDynamic* ExistingMID = Cast<UMaterialInstanceDynamic>(CurrentMat);
	if (ExistingMID)
	{
		return ExistingMID;
	}

	// Create a new MID from the current material
	UMaterialInstanceDynamic* NewMID = UMaterialInstanceDynamic::Create(CurrentMat, MeshComp);
	if (NewMID)
	{
		MeshComp->SetMaterial(SlotIndex, NewMID);
	}

	return NewMID;
}

// ─────────────────────────────────────────────────────────────────────────────
// GetSocketForSlotTag — accessory tag → socket name mapping
// ─────────────────────────────────────────────────────────────────────────────

FName UUWAvatarCustomizer::GetSocketForSlotTag(const FGameplayTag& SlotTag)
{
	if (SlotTag == UWTags::Avatar_Accessory_Head.GetTag())
	{
		return FName(TEXT("head_socket"));
	}
	if (SlotTag == UWTags::Avatar_Accessory_Face.GetTag())
	{
		return FName(TEXT("face_socket"));
	}
	if (SlotTag == UWTags::Avatar_Accessory_Back.GetTag())
	{
		return FName(TEXT("spine_03_socket"));
	}
	if (SlotTag == UWTags::Avatar_Accessory_Waist.GetTag())
	{
		return FName(TEXT("pelvis_socket"));
	}
	if (SlotTag == UWTags::Avatar_Accessory_HandL.GetTag())
	{
		return FName(TEXT("hand_l_socket"));
	}
	if (SlotTag == UWTags::Avatar_Accessory_HandR.GetTag())
	{
		return FName(TEXT("hand_r_socket"));
	}

	return NAME_None;
}
