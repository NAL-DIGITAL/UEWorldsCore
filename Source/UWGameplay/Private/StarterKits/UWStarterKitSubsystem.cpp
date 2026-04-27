// Copyright NALWorlds Team. All Rights Reserved.

#include "StarterKits/UWStarterKitSubsystem.h"
#include "StarterKits/UWGenreStarterKit.h"
#include "Core/UWLuaState.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/AssetManager.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY(LogUWStarterKit);

// ============================================================================
// Lifecycle
// ============================================================================

void UUWStarterKitSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogUWStarterKit, Log, TEXT("StarterKit subsystem initialized."));
}

void UUWStarterKitSubsystem::Deinitialize()
{
	CachedKits.Empty();
	bKitsCached = false;
	ActiveKit = nullptr;
	Super::Deinitialize();
}

// ============================================================================
// Kit Discovery
// ============================================================================

TArray<UUWGenreStarterKit*> UUWStarterKitSubsystem::GetAvailableKits()
{
	if (!bKitsCached)
	{
		DiscoverKits();
	}

	TArray<UUWGenreStarterKit*> Result;
	Result.Reserve(CachedKits.Num());
	for (const TObjectPtr<UUWGenreStarterKit>& Kit : CachedKits)
	{
		if (Kit)
		{
			Result.Add(Kit);
		}
	}
	return Result;
}

void UUWStarterKitSubsystem::RefreshAvailableKits()
{
	bKitsCached = false;
	CachedKits.Empty();
	DiscoverKits();
}

TArray<UUWGenreStarterKit*> UUWStarterKitSubsystem::FindKitsByTag(FName Tag) const
{
	TArray<UUWGenreStarterKit*> Result;
	for (const TObjectPtr<UUWGenreStarterKit>& Kit : CachedKits)
	{
		if (Kit && Kit->Tags.Contains(Tag))
		{
			Result.Add(Kit);
		}
	}
	return Result;
}

UUWGenreStarterKit* UUWStarterKitSubsystem::FindKitByID(FName KitID) const
{
	for (const TObjectPtr<UUWGenreStarterKit>& Kit : CachedKits)
	{
		if (Kit && Kit->KitID == KitID)
		{
			return Kit;
		}
	}
	return nullptr;
}

void UUWStarterKitSubsystem::DiscoverKits()
{
	CachedKits.Empty();

	const IAssetRegistry& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();

	TArray<FAssetData> AssetDataList;
	AssetRegistry.GetAssetsByClass(UUWGenreStarterKit::StaticClass()->GetClassPathName(), AssetDataList, true);

	for (const FAssetData& AssetData : AssetDataList)
	{
		UUWGenreStarterKit* Kit = Cast<UUWGenreStarterKit>(AssetData.GetAsset());
		if (Kit)
		{
			CachedKits.Add(Kit);
			UE_LOG(LogUWStarterKit, Log, TEXT("Discovered starter kit: %s (%s)"),
				*Kit->KitID.ToString(), *Kit->DisplayName.ToString());
		}
	}

	bKitsCached = true;
	UE_LOG(LogUWStarterKit, Log, TEXT("Discovered %d starter kit(s)."), CachedKits.Num());
}

// ============================================================================
// Kit Application
// ============================================================================

bool UUWStarterKitSubsystem::ApplyKit(UUWGenreStarterKit* Kit)
{
	if (!Kit)
	{
		UE_LOG(LogUWStarterKit, Warning, TEXT("ApplyKit called with null kit."));
		return false;
	}

	UE_LOG(LogUWStarterKit, Log, TEXT("======================================================"));
	UE_LOG(LogUWStarterKit, Log, TEXT("Applying starter kit: %s (%s)"),
		*Kit->KitID.ToString(), *Kit->DisplayName.ToString());
	UE_LOG(LogUWStarterKit, Log, TEXT("======================================================"));

	// --- Apply Game Mode Settings as CVars ---
	if (Kit->GameModeSettings.Num() > 0)
	{
		UE_LOG(LogUWStarterKit, Log, TEXT("  Applying %d game mode setting(s)..."), Kit->GameModeSettings.Num());
		ApplyCVarSettings(Kit->GameModeSettings);
	}

	// --- Apply Subsystem Settings as CVars ---
	for (const FUWStarterKitSubsystemConfig& SubsystemConfig : Kit->RequiredSubsystems)
	{
		UE_LOG(LogUWStarterKit, Log, TEXT("  Subsystem required: %s - %s"),
			*SubsystemConfig.SubsystemName.ToString(),
			*SubsystemConfig.Description.ToString());

		if (SubsystemConfig.DefaultSettings.Num() > 0)
		{
			UE_LOG(LogUWStarterKit, Log, TEXT("    Applying %d subsystem setting(s)..."),
				SubsystemConfig.DefaultSettings.Num());
			ApplyCVarSettings(SubsystemConfig.DefaultSettings);
		}
	}

	// --- Log Recommended Primitives ---
	if (Kit->RecommendedPrimitives.Num() > 0)
	{
		UE_LOG(LogUWStarterKit, Log, TEXT("  Recommended Primitives (%d):"), Kit->RecommendedPrimitives.Num());
		for (const FUWStarterKitPrimitive& Prim : Kit->RecommendedPrimitives)
		{
			UE_LOG(LogUWStarterKit, Log, TEXT("    [%s] %s - %s"),
				*Prim.Category.ToString(),
				*Prim.DisplayName.ToString(),
				Prim.ActorClass ? *Prim.ActorClass->GetName() : TEXT("null"));
		}
	}

	// --- Log Game Mode ---
	if (Kit->DefaultGameMode)
	{
		UE_LOG(LogUWStarterKit, Log, TEXT("  Default game mode: %s"), *Kit->DefaultGameMode->GetName());
	}

	// --- Log Player Count ---
	UE_LOG(LogUWStarterKit, Log, TEXT("  Player range: %d-%d (SP: %s, MP: %s)"),
		Kit->MinPlayers, Kit->MaxPlayers,
		Kit->bSupportsSinglePlayer ? TEXT("Yes") : TEXT("No"),
		Kit->bSupportsMultiplayer ? TEXT("Yes") : TEXT("No"));

	// --- Execute Lua Template Script ---
	if (!Kit->LuaTemplateScript.IsEmpty())
	{
		UE_LOG(LogUWStarterKit, Log, TEXT("  Executing Lua template script (%d chars)..."),
			Kit->LuaTemplateScript.Len());
		ExecuteLuaScript(Kit->LuaTemplateScript);
	}

	// --- Store Active Kit ---
	ActiveKit = Kit;

	UE_LOG(LogUWStarterKit, Log, TEXT("  Kit applied successfully."));
	UE_LOG(LogUWStarterKit, Log, TEXT("======================================================"));

	OnStarterKitApplied.Broadcast(Kit);
	return true;
}

void UUWStarterKitSubsystem::ClearActiveKit()
{
	if (ActiveKit)
	{
		UE_LOG(LogUWStarterKit, Log, TEXT("Clearing active kit: %s"), *ActiveKit->KitID.ToString());
		ActiveKit = nullptr;
	}
}

// ============================================================================
// Internal Helpers
// ============================================================================

void UUWStarterKitSubsystem::ApplyCVarSettings(const TMap<FName, FString>& Settings)
{
	for (const auto& [CVarName, Value] : Settings)
	{
		IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(*CVarName.ToString());
		if (CVar)
		{
			CVar->Set(*Value, ECVF_SetByCode);
			UE_LOG(LogUWStarterKit, Log, TEXT("    CVar '%s' = '%s'"),
				*CVarName.ToString(), *Value);
		}
		else
		{
			UE_LOG(LogUWStarterKit, Warning, TEXT("    CVar '%s' not found, skipping."),
				*CVarName.ToString());
		}
	}
}

void UUWStarterKitSubsystem::ExecuteLuaScript(const FString& Script)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		UE_LOG(LogUWStarterKit, Warning, TEXT("    No world available for Lua execution."));
		return;
	}

	// UUWLuaState is a UObject (ULuaState subclass), not a subsystem.
	// Iterate over existing instances to find one associated with our world.
	UUWLuaState* LuaState = nullptr;
	for (TObjectIterator<UUWLuaState> It; It; ++It)
	{
		UUWLuaState* Candidate = *It;
		if (IsValid(Candidate))
		{
			// Prefer a state whose outer chain leads to our world
			if (Candidate->GetWorld() == World)
			{
				LuaState = Candidate;
				break;
			}
			// Fall back to any valid state if world-specific one not found
			if (!LuaState)
			{
				LuaState = Candidate;
			}
		}
	}

	if (LuaState)
	{
		FString Error;
		const bool bSuccess = LuaState->ExecuteLuaString(Script, Error);
		if (bSuccess)
		{
			UE_LOG(LogUWStarterKit, Log, TEXT("    Lua script executed successfully."));
		}
		else
		{
			UE_LOG(LogUWStarterKit, Warning, TEXT("    Lua script error: %s"), *Error);
		}
	}
	else
	{
		UE_LOG(LogUWStarterKit, Log,
			TEXT("    UWLuaState not available, skipping Lua template execution. "
			     "Script will be available via Kit->LuaTemplateScript for manual execution."));
	}
}
