// Copyright NALWorlds Team. All Rights Reserved.

#include "Network/UWNetworkPresets.h"
#include "GameFramework/Actor.h"

FUWNetworkSettings UUWNetworkPresets::GetSettingsForPreset(EUWNetworkPreset Preset)
{
	FUWNetworkSettings Settings;

	switch (Preset)
	{
	case EUWNetworkPreset::Static:
		Settings.NetUpdateFrequency = 0.0f;
		Settings.MinNetUpdateFrequency = 0.0f;
		Settings.NetDormancy = DORM_DormantAll;
		Settings.NetCullDistanceSquared = 0.0f; // Infinite
		Settings.NetPriority = 0.1f;
		Settings.bAlwaysRelevant = false;
		Settings.bOnlyRelevantToOwner = false;
		break;

	case EUWNetworkPreset::LowFrequency:
		Settings.NetUpdateFrequency = 2.0f;
		Settings.MinNetUpdateFrequency = 0.5f;
		Settings.NetDormancy = DORM_DormantPartial;
		Settings.NetCullDistanceSquared = 225000000.0f; // 15000 units
		Settings.NetPriority = 0.5f;
		Settings.bAlwaysRelevant = false;
		Settings.bOnlyRelevantToOwner = false;
		break;

	case EUWNetworkPreset::MediumFrequency:
		Settings.NetUpdateFrequency = 10.0f;
		Settings.MinNetUpdateFrequency = 2.0f;
		Settings.NetDormancy = DORM_DormantPartial;
		Settings.NetCullDistanceSquared = 160000000.0f; // ~12650 units
		Settings.NetPriority = 1.0f;
		Settings.bAlwaysRelevant = false;
		Settings.bOnlyRelevantToOwner = false;
		break;

	case EUWNetworkPreset::HighFrequency:
		Settings.NetUpdateFrequency = 30.0f;
		Settings.MinNetUpdateFrequency = 10.0f;
		Settings.NetDormancy = DORM_Awake;
		Settings.NetCullDistanceSquared = 400000000.0f; // 20000 units
		Settings.NetPriority = 2.0f;
		Settings.bAlwaysRelevant = true;
		Settings.bOnlyRelevantToOwner = false;
		break;

	case EUWNetworkPreset::PlayerControlled:
		Settings.NetUpdateFrequency = 60.0f;
		Settings.MinNetUpdateFrequency = 30.0f;
		Settings.NetDormancy = DORM_Never;
		Settings.NetCullDistanceSquared = 0.0f; // Infinite
		Settings.NetPriority = 3.0f;
		Settings.bAlwaysRelevant = true;
		Settings.bOnlyRelevantToOwner = false;
		break;

	case EUWNetworkPreset::Custom:
	default:
		// Return default-constructed settings
		break;
	}

	return Settings;
}

void UUWNetworkPresets::ApplyPresetToActor(AActor* Actor, EUWNetworkPreset Preset)
{
	if (!Actor || Preset == EUWNetworkPreset::Custom)
	{
		return;
	}

	const FUWNetworkSettings Settings = GetSettingsForPreset(Preset);
	ApplySettingsToActor(Actor, Settings);
}

void UUWNetworkPresets::ApplySettingsToActor(AActor* Actor, const FUWNetworkSettings& Settings)
{
	if (!Actor)
	{
		return;
	}

	Actor->SetNetUpdateFrequency(Settings.NetUpdateFrequency);
	Actor->SetMinNetUpdateFrequency(Settings.MinNetUpdateFrequency);
	Actor->SetNetCullDistanceSquared(Settings.NetCullDistanceSquared);
	Actor->NetPriority = Settings.NetPriority;
	Actor->SetNetDormancy(Settings.NetDormancy);
	Actor->bAlwaysRelevant = Settings.bAlwaysRelevant;
	Actor->bOnlyRelevantToOwner = Settings.bOnlyRelevantToOwner;
}
