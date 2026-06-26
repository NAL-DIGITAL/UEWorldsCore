// Copyright NALWorlds Team. All Rights Reserved.

#include "UWMaterialRegistry.h"
#include "UWMaterialDef.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/GameInstance.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWMaterialRegistry, Log, All);

void UUWMaterialRegistry::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Eagerly populate from the AssetRegistry. If the registry hasn't finished
	// its initial scan yet (e.g. during very early startup), the call is still
	// safe — it will simply return whatever assets are currently known, and
	// callers can invoke ScanAndRegisterAllMaterials() again later.
	ScanAndRegisterAllMaterials();
}

void UUWMaterialRegistry::Deinitialize()
{
	Materials.Empty();
	Super::Deinitialize();
}

UUWMaterialRegistry* UUWMaterialRegistry::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	const UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return nullptr;
	}
	UGameInstance* GI = World->GetGameInstance();
	return GI ? GI->GetSubsystem<UUWMaterialRegistry>() : nullptr;
}

void UUWMaterialRegistry::RegisterMaterial(UUWMaterialDef* Def)
{
	if (!Def)
	{
		return;
	}
	if (!Def->MaterialTag.IsValid())
	{
		UE_LOG(LogUWMaterialRegistry, Warning,
			TEXT("RegisterMaterial: '%s' has no MaterialTag — skipped."),
			*Def->GetName());
		return;
	}

	Materials.Add(Def->MaterialTag, Def);
}

UUWMaterialDef* UUWMaterialRegistry::FindMaterial(FGameplayTag MaterialTag) const
{
	if (!MaterialTag.IsValid())
	{
		return nullptr;
	}
	const TObjectPtr<UUWMaterialDef>* Found = Materials.Find(MaterialTag);
	return Found ? Found->Get() : nullptr;
}

void UUWMaterialRegistry::ScanAndRegisterAllMaterials()
{
	// The AssetRegistry module is always loaded by the engine; LoadModuleChecked
	// is safe here. We use GetAssetsByClass with bSearchSubClasses=true so any
	// project-specific subclasses of UUWMaterialDef are also picked up.
	const FAssetRegistryModule& AssetRegistryModule =
		FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
	const IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();

	TArray<FAssetData> AssetDataList;
	AssetRegistry.GetAssetsByClass(
		UUWMaterialDef::StaticClass()->GetClassPathName(),
		AssetDataList,
		/*bSearchSubClasses=*/true);

	int32 NewlyRegistered = 0;
	for (const FAssetData& Data : AssetDataList)
	{
		if (UUWMaterialDef* Def = Cast<UUWMaterialDef>(Data.GetAsset()))
		{
			if (Def->MaterialTag.IsValid())
			{
				Materials.Add(Def->MaterialTag, Def);
				++NewlyRegistered;
			}
		}
	}

	UE_LOG(LogUWMaterialRegistry, Log,
		TEXT("Scanned AssetRegistry: %d UUWMaterialDef assets found, %d registered (total now %d)."),
		AssetDataList.Num(), NewlyRegistered, Materials.Num());
}
