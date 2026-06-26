// Copyright NALWorlds Team. All Rights Reserved.

#include "UWMaterialComponent.h"
#include "UWMaterialDef.h"
#include "UWMaterialRegistry.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

UUWMaterialComponent::UUWMaterialComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWMaterialComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UUWMaterialComponent, MaterialTag);
}

UUWMaterialDef* UUWMaterialComponent::GetMaterialDef() const
{
	if (!MaterialTag.IsValid())
	{
		return nullptr;
	}
	if (UUWMaterialRegistry* Registry = UUWMaterialRegistry::Get(this))
	{
		return Registry->FindMaterial(MaterialTag);
	}
	return nullptr;
}

void UUWMaterialComponent::SetMaterial(FGameplayTag NewTag)
{
	// Server-authoritative: silently ignore on clients. The owner is expected
	// to be a replicated actor; if HasAuthority() is unavailable (no owner
	// yet, default-constructed component), we still apply locally for
	// editor-time / non-networked usage.
	const AActor* Owner = GetOwner();
	if (Owner && Owner->GetWorld() && !Owner->HasAuthority())
	{
		return;
	}

	if (NewTag == MaterialTag)
	{
		return;
	}

	const FGameplayTag OldTag = MaterialTag;
	MaterialTag = NewTag;

	// Server-side: notify locally immediately. Clients will see this through
	// OnRep_MaterialTag once the replicated value arrives.
	OnMaterialChanged.Broadcast(OldTag, NewTag);
}

void UUWMaterialComponent::OnRep_MaterialTag(FGameplayTag OldTag)
{
	OnMaterialChanged.Broadcast(OldTag, MaterialTag);
}
