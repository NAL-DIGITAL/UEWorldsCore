// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "Interfaces/UWTeamMember.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"
#include "UWTurretTestDoubles.generated.h"

/**
 * Minimal test double: a team-aware, damageable actor for driving turret tests.
 * Health is public so specs can assert on it directly.
 *
 * It carries a scene component as its root, and that is not decoration. A bare AActor has
 * no root, so SpawnActor silently DROPS the spawn transform (AActor::PostSpawnInitialize
 * applies it only when there is a scene root) and GetActorLocation() answers
 * FVector::ZeroVector forever. Every distance the turret measures against such a double is
 * 0, which does not merely weaken the range tests - it makes "outside AcquireRadius" and
 * "the farther of two enemies" assert against a world where everything is in the same spot.
 */
UCLASS()
class ATestDamageableActor : public AActor, public IUWTeamMember, public IUWDamageable
{
	GENERATED_BODY()

public:
	ATestDamageableActor()
	{
		SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	}

	UPROPERTY()
	float Health = 100.f;

	UPROPERTY()
	int32 TeamId = 1;

	// IUWTeamMember
	virtual int32 GetTeamId_Implementation() const override { return TeamId; }
	virtual void SetTeamId_Implementation(int32 NewTeamId) override { TeamId = NewTeamId; }
	virtual bool IsFriendly_Implementation(const AActor* OtherActor) const override
	{
		if (OtherActor && OtherActor->Implements<UUWTeamMember>())
		{
			return TeamId == IUWTeamMember::Execute_GetTeamId(OtherActor);
		}
		return false;
	}

	// IUWDamageable
	virtual float ApplyDamage_Implementation(const FUWDamageContext& Context) override
	{
		const float Dealt = Context.BaseDamage;
		Health -= Dealt;
		return Dealt;
	}
	virtual float GetResistance_Implementation(FGameplayTag DamageType) const override { return 0.f; }
	virtual FGameplayTag GetHitZone_Implementation(FName BoneName) const override { return FGameplayTag(); }
};

/** Team-aware but NOT damageable — used to prove the turret ignores non-damageable actors. */
UCLASS()
class ATestTeamOnlyActor : public AActor, public IUWTeamMember
{
	GENERATED_BODY()

public:
	ATestTeamOnlyActor()
	{
		// Same reason as above: without a root this actor cannot be anywhere.
		SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	}

	UPROPERTY()
	int32 TeamId = 1;

	virtual int32 GetTeamId_Implementation() const override { return TeamId; }
	virtual void SetTeamId_Implementation(int32 NewTeamId) override { TeamId = NewTeamId; }
};
