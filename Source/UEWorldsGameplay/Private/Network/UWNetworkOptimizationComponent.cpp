// Copyright NALWorlds Team. All Rights Reserved.

#include "Network/UWNetworkOptimizationComponent.h"
#include "GameFramework/Character.h"
#include "UEWorldsGameplay.h"

UUWNetworkOptimizationComponent::UUWNetworkOptimizationComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(false);
}

void UUWNetworkOptimizationComponent::BeginPlay()
{
	Super::BeginPlay();

	if (bApplyOnBeginPlay)
	{
		AActor* Owner = GetOwner();
		if (Owner && Owner->HasAuthority())
		{
			ApplyNetworkPreset();
		}
	}
}

void UUWNetworkOptimizationComponent::ApplyNetworkPreset()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	EUWNetworkPreset ResolvedPreset = NetworkPreset;

	if (ResolvedPreset == EUWNetworkPreset::Custom)
	{
		ResolvedPreset = DetectPresetFromOwner();
	}

	if (ResolvedPreset != EUWNetworkPreset::Custom)
	{
		UUWNetworkPresets::ApplyPresetToActor(Owner, ResolvedPreset);

		UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("NetworkOptimization: Applied preset %d to %s"),
			static_cast<uint8>(ResolvedPreset), *Owner->GetName());
	}
	else
	{
		// Still Custom after auto-detect — apply custom settings directly
		UUWNetworkPresets::ApplySettingsToActor(Owner, CustomSettings);

		UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("NetworkOptimization: Applied custom settings to %s"),
			*Owner->GetName());
	}
}

EUWNetworkPreset UUWNetworkOptimizationComponent::GetResolvedPreset() const
{
	if (NetworkPreset != EUWNetworkPreset::Custom)
	{
		return NetworkPreset;
	}

	return DetectPresetFromOwner();
}

EUWNetworkPreset UUWNetworkOptimizationComponent::DetectPresetFromOwner() const
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return EUWNetworkPreset::Custom;
	}

	// Check if it's a character first (most specific)
	if (Owner->IsA<ACharacter>())
	{
		return EUWNetworkPreset::PlayerControlled;
	}

	// Check class name for heuristic matching
	const FString ClassName = Owner->GetClass()->GetName();

	if (ClassName.Contains(TEXT("Water")) || ClassName.Contains(TEXT("EffectVolume")))
	{
		return EUWNetworkPreset::Static;
	}

	if (ClassName.Contains(TEXT("Door")) || ClassName.Contains(TEXT("Spawner")) ||
		ClassName.Contains(TEXT("Portal")) || ClassName.Contains(TEXT("Teleporter")))
	{
		return EUWNetworkPreset::LowFrequency;
	}

	if (ClassName.Contains(TEXT("Pickup")) || ClassName.Contains(TEXT("Destructible")) ||
		ClassName.Contains(TEXT("Platform")))
	{
		return EUWNetworkPreset::MediumFrequency;
	}

	if (ClassName.Contains(TEXT("Projectile")))
	{
		return EUWNetworkPreset::HighFrequency;
	}

	// Safe default for UWPrimitive derivatives
	return EUWNetworkPreset::LowFrequency;
}
