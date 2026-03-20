// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Avatar/UWAvatarProfileTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "UWAvatarCustomizer.generated.h"

class USkeletalMeshComponent;
class UUWAvatarComponent;

/**
 * Stateless function library for applying avatar customizations.
 * FUWAvatarProfile is the single source of truth — call ApplyProfile()
 * after any edit and it reconciles the mesh to match.
 */
UCLASS()
class UWAVATAR_API UUWAvatarCustomizer : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Apply a full avatar profile to a skeletal mesh component. */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Customize")
	static void ApplyProfile(
		USkeletalMeshComponent* MeshComp,
		AActor* OwnerActor,
		const FUWAvatarProfile& Profile,
		const FUWAvatarImportMetadata& Metadata);

	/** Apply material color overrides to mesh. */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Customize")
	static void ApplyMaterials(
		USkeletalMeshComponent* MeshComp,
		const TArray<FUWAvatarMaterialOverride>& Overrides,
		const FUWAvatarImportMetadata& Metadata);

	/** Apply morph target overrides. */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Customize")
	static void ApplyMorphs(
		USkeletalMeshComponent* MeshComp,
		const TArray<FUWAvatarMorphOverride>& Overrides);

	/** Apply accessories (attach/detach child components). */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Customize")
	static void ApplyAccessories(
		AActor* OwnerActor,
		const TArray<FUWAvatarAccessory>& Accessories);

	/** Bridge: translate FUWAvatarProfile into UUWAvatarComponent calls. */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Customize")
	static void ApplyProfileToAvatarComponent(
		UUWAvatarComponent* AvatarComp,
		const FUWAvatarProfile& Profile);

private:
	/** Get or create MID for a material slot. */
	static UMaterialInstanceDynamic* GetOrCreateMID(
		USkeletalMeshComponent* MeshComp, int32 SlotIndex);

	/** Map accessory SlotTag to socket name. */
	static FName GetSocketForSlotTag(const FGameplayTag& SlotTag);

	/** Component tag used to identify avatar accessory child components. */
	static const FName AvatarAccessoryTag;

	// Tests need access to private helpers
	friend class FAvatarCustomizerSocketMapping;
	friend class FAvatarCustomizerMorphOverrides;
	friend class FAvatarCustomizerMIDCreation;
};
