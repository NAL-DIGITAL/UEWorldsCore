// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWCrate.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "Inventory/UWLootTable.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWCrate::AUWCrate()
{
	MaxHealth = 50.0f;
	MinTrustRank = 1;
}

void AUWCrate::BeginPlay()
{
	Super::BeginPlay();
}

void AUWCrate::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWCrate, bIsCrateBroken);
}

void AUWCrate::OnRep_IsBroken()
{
	if (bIsCrateBroken)
	{
		OnCrateBroken.Broadcast(this);
	}
	else
	{
		OnCrateRespawned.Broadcast(this);
	}
}

float AUWCrate::ApplyDamage_Implementation(const FUWDamageContext& Context)
{
	if (!HasAuthority() || bIsCrateBroken || !IsActive())
	{
		return 0.0f;
	}

	const float Resistance = GetResistance(Context.DamageType);
	const float FinalDamage = FMath::Max(Context.BaseDamage * (1.0f - Resistance), 0.0f);

	CurrentHealth = FMath::Max(CurrentHealth - FinalDamage, 0.0f);

	UE_LOG(LogUWObjects, Verbose, TEXT("Crate %s: Took %.1f damage (%.1f remaining)"),
		*GetName(), FinalDamage, CurrentHealth);

	if (CurrentHealth <= 0.0f)
	{
		bIsCrateBroken = true;

		// Swap meshes via parent's visual destruction
		if (IntactMesh)
		{
			IntactMesh->SetVisibility(false);
			IntactMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		if (DestroyedMesh)
		{
			DestroyedMesh->SetVisibility(true);
			DestroyedMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		}

		// Generate loot from loot table
		if (LootTable)
		{
			TArray<FUWItemStack> Loot = LootTable->GenerateLoot();
			UE_LOG(LogUWObjects, Verbose, TEXT("Crate %s: Generated %d loot stacks"), *GetName(), Loot.Num());
		}

		// Broadcast events
		OnObjectDestroyed.Broadcast(this, Context);
		OnCrateBroken.Broadcast(this);
		K2_OnCrateBroken();

		// Send signal
		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("Destroyed"));
		Payload.RelatedActor = Context.Instigator.Get();
		Payload.Value = Context.BaseDamage;
		Payload.Location = Context.HitLocation;
		SendSignal(FName(TEXT("Destroyed")), Payload);

		UE_LOG(LogUWObjects, Verbose, TEXT("Crate %s: Broken"), *GetName());

		// Schedule respawn
		if (bRespawns && RespawnDelay > 0.0f)
		{
			GetWorldTimerManager().SetTimer(RespawnTimerHandle, this, &AUWCrate::HandleRespawn, RespawnDelay, false);
		}
	}

	return FinalDamage;
}

TArray<FUWItemStack> AUWCrate::GenerateLoot()
{
	if (!LootTable)
	{
		return TArray<FUWItemStack>();
	}

	return LootTable->GenerateLoot();
}

void AUWCrate::Respawn()
{
	if (!HasAuthority())
	{
		return;
	}

	bIsCrateBroken = false;
	CurrentHealth = MaxHealth;

	// Restore visuals: show intact mesh, hide destroyed mesh
	if (IntactMesh)
	{
		IntactMesh->SetVisibility(true);
		IntactMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}

	if (DestroyedMesh)
	{
		DestroyedMesh->SetVisibility(false);
		DestroyedMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	OnCrateRespawned.Broadcast(this);
	K2_OnCrateRespawned();

	UE_LOG(LogUWObjects, Verbose, TEXT("Crate %s: Respawned"), *GetName());
}

void AUWCrate::HandleRespawn()
{
	Respawn();
}

void AUWCrate::Reset()
{
	Super::Reset();

	bIsCrateBroken = false;
	GetWorldTimerManager().ClearTimer(RespawnTimerHandle);

	// Restore visuals
	if (IntactMesh)
	{
		IntactMesh->SetVisibility(true);
		IntactMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}

	if (DestroyedMesh)
	{
		DestroyedMesh->SetVisibility(false);
		DestroyedMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}
