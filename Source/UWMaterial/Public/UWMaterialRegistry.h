// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWMaterialRegistry — GameInstanceSubsystem that resolves MaterialTag → UUWMaterialDef.
//
// The registry is the only canonical source of material defs at runtime. Other
// systems (combat, thermal bridge, reactions, AI) query it by GameplayTag.
//
// See docs/architecture/universal-simulation-architecture.md sections 6.4, 10.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWMaterialRegistry.generated.h"

class UUWMaterialDef;

UCLASS()
class UWMATERIAL_API UUWMaterialRegistry : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// UGameInstanceSubsystem interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Convenience accessor mirroring the project's Get(WorldContext) idiom. */
	UFUNCTION(BlueprintPure, Category = "UW|Material", meta = (WorldContext = "WorldContextObject"))
	static UUWMaterialRegistry* Get(const UObject* WorldContextObject);

	/**
	 * Register a material def under its MaterialTag. Safe to call repeatedly;
	 * later calls with the same tag replace the previous mapping.
	 *
	 * No-op if Def is null or has an empty MaterialTag.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Material")
	void RegisterMaterial(UUWMaterialDef* Def);

	/** Look up a material def by tag. Returns nullptr if not registered. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Material")
	UUWMaterialDef* FindMaterial(FGameplayTag MaterialTag) const;

	/**
	 * Scan the AssetRegistry for every UUWMaterialDef asset and register them.
	 * Called automatically on Initialize; can be re-invoked at runtime if new
	 * assets have streamed in (e.g. after a GameFeature plugin activation).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Material")
	void ScanAndRegisterAllMaterials();

	/** Number of registered materials (debug / introspection). */
	UFUNCTION(BlueprintPure, Category = "UW|Material")
	int32 GetRegisteredCount() const { return Materials.Num(); }

private:
	/** Tag → DataAsset lookup. UPROPERTY keeps the defs alive while registered. */
	UPROPERTY()
	TMap<FGameplayTag, TObjectPtr<UUWMaterialDef>> Materials;
};
