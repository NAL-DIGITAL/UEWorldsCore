// Copyright NALWorlds Team. All Rights Reserved.

#include "Defense/UWLaneTower.h"
#include "Defense/UWTurretComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Net/UnrealNetwork.h"

AUWLaneTower::AUWLaneTower()
{
	bReplicates = true;
	PrimaryActorTick.bCanEverTick = false; // the turret component ticks itself

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	SetRootComponent(MeshComponent);
	MeshComponent->SetIsReplicated(true);

	// The turret reads this owner's team via IUWTeamMember, so no extra propagation needed.
	Turret = CreateDefaultSubobject<UUWTurretComponent>(TEXT("Turret"));
}

void AUWLaneTower::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AUWLaneTower, TeamId);
	DOREPLIFETIME(AUWLaneTower, Health);
	DOREPLIFETIME(AUWLaneTower, MaxHealth);
}

void AUWLaneTower::Configure(int32 InTeamId)
{
	if (!HasAuthority())
	{
		return;
	}
	// Route through the interface so any override stays consistent.
	IUWTeamMember::Execute_SetTeamId(this, InTeamId);
}

bool AUWLaneTower::IsFriendly_Implementation(const AActor* OtherActor) const
{
	if (OtherActor && OtherActor->Implements<UUWTeamMember>())
	{
		return TeamId == IUWTeamMember::Execute_GetTeamId(OtherActor);
	}
	return false;
}

float AUWLaneTower::ApplyDamage_Implementation(const FUWDamageContext& Context)
{
	// Server-authoritative: clients never mutate health locally.
	if (!HasAuthority())
	{
		return 0.f;
	}

	const float Dealt = FMath::Min(Health, Context.BaseDamage);
	Health -= Dealt;

	OnDamaged.Broadcast(Health, Context.Instigator.Get());

	if (Health <= 0.f)
	{
		OnTowerDestroyed.Broadcast(this);
		Destroy();
	}

	return Dealt;
}
