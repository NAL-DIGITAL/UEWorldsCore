// Copyright NALWorlds Team. All Rights Reserved.

#include "Avatar/UWAvatarWorldSubsystem.h"
#include "Avatar/UWAvatarImporter.h"
#include "Avatar/UWAvatarPersistence.h"
#include "Avatar/UWAvatarCustomizer.h"
#include "Avatar/UWAvatarComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "UWAvatar.h"

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

void UUWAvatarWorldSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Importer = NewObject<UUWAvatarImporter>(this);
	Persistence = NewObject<UUWAvatarPersistence>(this);

	UE_LOG(LogUWAvatar, Log, TEXT("UWAvatarWorldSubsystem initialized"));
}

void UUWAvatarWorldSubsystem::Deinitialize()
{
	ActiveAvatars.Empty();
	Importer = nullptr;
	Persistence = nullptr;

	UE_LOG(LogUWAvatar, Log, TEXT("UWAvatarWorldSubsystem deinitialized"));

	Super::Deinitialize();
}

// ---------------------------------------------------------------------------
// ApplyAvatar
// ---------------------------------------------------------------------------

void UUWAvatarWorldSubsystem::ApplyAvatar(AActor* TargetActor, const FUWAvatarProfile& Profile)
{
	if (!TargetActor || Profile.Source.SourceHash.IsEmpty())
	{
		return;
	}

	// Import / load from cache
	if (!Importer->IsCached(Profile.Source.SourceHash))
	{
		// Source not cached — attempt to load; if unavailable, bail.
		// Full download-from-URL path will be added when remote sync is implemented.
		if (!Importer->LoadFromCache(Profile.Source.SourceHash))
		{
			UE_LOG(LogUWAvatar, Warning,
				TEXT("ApplyAvatar: avatar source not found in cache: %s"), *Profile.Source.SourceHash);
			return;
		}
	}
	else
	{
		Importer->LoadFromCache(Profile.Source.SourceHash);
	}

	// Find skeletal mesh component on the target actor
	USkeletalMeshComponent* MeshComp = TargetActor->FindComponentByClass<USkeletalMeshComponent>();
	if (!MeshComp)
	{
		UE_LOG(LogUWAvatar, Warning,
			TEXT("ApplyAvatar: actor '%s' has no USkeletalMeshComponent"), *TargetActor->GetName());
		return;
	}

	// Apply the VRM mesh if available
	USkeletalMesh* VRMMesh = Importer->GetImportedMesh();
	if (VRMMesh)
	{
		MeshComp->SetSkeletalMesh(VRMMesh);
	}

	// Apply customizations (materials, morphs, accessories)
	UUWAvatarCustomizer::ApplyProfile(MeshComp, TargetActor, Profile, Importer->GetMetadata());

	// Bridge to legacy UUWAvatarComponent if present on the actor
	if (UUWAvatarComponent* AvatarComp = TargetActor->FindComponentByClass<UUWAvatarComponent>())
	{
		UUWAvatarCustomizer::ApplyProfileToAvatarComponent(AvatarComp, Profile);
	}

	// Track the active profile
	ActiveAvatars.Add(TargetActor, Profile);

	UE_LOG(LogUWAvatar, Log,
		TEXT("ApplyAvatar: applied profile '%s' to actor '%s'"),
		*Profile.DisplayName, *TargetActor->GetName());
}

// ---------------------------------------------------------------------------
// AssignRandomProfile
// ---------------------------------------------------------------------------

void UUWAvatarWorldSubsystem::AssignRandomProfile(AActor* NPCActor, const FGameplayTagContainer& PoolTags)
{
	if (!NPCActor || !Persistence)
	{
		return;
	}

	TArray<FUWAvatarProfile> AllProfiles;
	Persistence->LoadProfiles(AllProfiles);

	if (AllProfiles.IsEmpty())
	{
		UE_LOG(LogUWAvatar, Warning, TEXT("AssignRandomProfile: no profiles available"));
		return;
	}

	// Filter by tags if provided (future: match on catalog tags)
	// For now, use all profiles when PoolTags is empty
	TArray<FUWAvatarProfile>& Pool = AllProfiles;

	// Pick a random profile
	const int32 Index = FMath::RandRange(0, Pool.Num() - 1);
	FUWAvatarProfile SelectedProfile = Pool[Index];

	// Randomize hue +/-15% on material overrides for visual variety
	for (FUWAvatarMaterialOverride& MatOverride : SelectedProfile.MaterialOverrides)
	{
		auto RandomizeColor = [](FLinearColor& Color)
		{
			FLinearColor HSV = Color.LinearRGBToHSV();
			const float HueShift = FMath::FRandRange(-0.15f, 0.15f) * 360.0f;
			HSV.R = FMath::Fmod(HSV.R + HueShift + 360.0f, 360.0f);
			Color = HSV.HSVToLinearRGB();
		};

		RandomizeColor(MatOverride.BaseColor);
		RandomizeColor(MatOverride.ShadeColor);
	}

	ApplyAvatar(NPCActor, SelectedProfile);
}

// ---------------------------------------------------------------------------
// RemoveAvatar
// ---------------------------------------------------------------------------

void UUWAvatarWorldSubsystem::RemoveAvatar(AActor* TargetActor)
{
	if (!TargetActor)
	{
		return;
	}

	ActiveAvatars.Remove(TargetActor);

	// Reset the skeletal mesh component to empty — caller can re-assign a default mesh
	USkeletalMeshComponent* MeshComp = TargetActor->FindComponentByClass<USkeletalMeshComponent>();
	if (MeshComp)
	{
		MeshComp->SetSkeletalMesh(nullptr);
	}

	UE_LOG(LogUWAvatar, Log,
		TEXT("RemoveAvatar: cleared avatar from actor '%s'"), *TargetActor->GetName());
}

// ---------------------------------------------------------------------------
// Queries
// ---------------------------------------------------------------------------

bool UUWAvatarWorldSubsystem::GetActiveProfile(AActor* Actor, FUWAvatarProfile& OutProfile) const
{
	if (!Actor)
	{
		return false;
	}

	const FUWAvatarProfile* Found = ActiveAvatars.Find(Actor);
	if (Found)
	{
		OutProfile = *Found;
		return true;
	}

	return false;
}

int32 UUWAvatarWorldSubsystem::GetActiveAvatarCount() const
{
	// Return count excluding stale (destroyed) actor entries.
	// We don't mutate here (const), so just count valid ones.
	int32 Count = 0;
	for (const auto& Pair : ActiveAvatars)
	{
		if (Pair.Key.IsValid())
		{
			++Count;
		}
	}
	return Count;
}

// ---------------------------------------------------------------------------
// Internal
// ---------------------------------------------------------------------------

void UUWAvatarWorldSubsystem::PurgeStaleEntries()
{
	for (auto It = ActiveAvatars.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid())
		{
			It.RemoveCurrent();
		}
	}
}
