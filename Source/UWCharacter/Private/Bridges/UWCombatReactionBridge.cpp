// Copyright NALWorlds Team. All Rights Reserved.

#include "Bridges/UWCombatReactionBridge.h"
#include "Combat/UWWeaponComponent.h"
#include "Combat/UWMeleeAttack.h"
#include "Components/Character/ALSXTImpactReactionComponent.h"
#include "Settings/ALSXTCollisionSettings.h"
#include "Utility/AlsxtStructs.h"

TMap<FGameplayTag, FGameplayTag> UUWCombatReactionBridge::DamageTypeToFormMap;
TMap<FName, FGameplayTag> UUWCombatReactionBridge::BoneToLocationMap;
bool UUWCombatReactionBridge::bMapsInitialized = false;

UUWCombatReactionBridge::UUWCombatReactionBridge()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWCombatReactionBridge::InitializeMaps()
{
	if (bMapsInitialized) return;

	// Damage type -> Impact form
	DamageTypeToFormMap.Add(
		FGameplayTag::RequestGameplayTag(FName("UW.Damage.Physical")),
		FGameplayTag::RequestGameplayTag(FName("Als.Impact Form.Blunt")));
	DamageTypeToFormMap.Add(
		FGameplayTag::RequestGameplayTag(FName("UW.Damage.Slash")),
		FGameplayTag::RequestGameplayTag(FName("Als.Impact Form.Slash")));
	DamageTypeToFormMap.Add(
		FGameplayTag::RequestGameplayTag(FName("UW.Damage.Pierce")),
		FGameplayTag::RequestGameplayTag(FName("Als.Impact Form.Pierce")));
	DamageTypeToFormMap.Add(
		FGameplayTag::RequestGameplayTag(FName("UW.Damage.Fire")),
		FGameplayTag::RequestGameplayTag(FName("Als.Impact Form.Burn")));
	DamageTypeToFormMap.Add(
		FGameplayTag::RequestGameplayTag(FName("UW.Damage.Explosion")),
		FGameplayTag::RequestGameplayTag(FName("Als.Impact Form.Blunt")));

	// Bone name -> Impact location
	BoneToLocationMap.Add(FName("head"), FGameplayTag::RequestGameplayTag(FName("Als.Impact Location.Head")));
	BoneToLocationMap.Add(FName("Head"), FGameplayTag::RequestGameplayTag(FName("Als.Impact Location.Head")));
	BoneToLocationMap.Add(FName("neck_01"), FGameplayTag::RequestGameplayTag(FName("Als.Impact Location.Head")));
	BoneToLocationMap.Add(FName("spine_03"), FGameplayTag::RequestGameplayTag(FName("Als.Impact Location.Chest")));
	BoneToLocationMap.Add(FName("spine_02"), FGameplayTag::RequestGameplayTag(FName("Als.Impact Location.Chest")));
	BoneToLocationMap.Add(FName("spine_01"), FGameplayTag::RequestGameplayTag(FName("Als.Impact Location.Chest")));
	BoneToLocationMap.Add(FName("pelvis"), FGameplayTag::RequestGameplayTag(FName("Als.Impact Location.Pelvis")));
	BoneToLocationMap.Add(FName("upperarm_l"), FGameplayTag::RequestGameplayTag(FName("Als.Impact Location.Left Arm")));
	BoneToLocationMap.Add(FName("upperarm_r"), FGameplayTag::RequestGameplayTag(FName("Als.Impact Location.Right Arm")));
	BoneToLocationMap.Add(FName("lowerarm_l"), FGameplayTag::RequestGameplayTag(FName("Als.Impact Location.Left Arm")));
	BoneToLocationMap.Add(FName("lowerarm_r"), FGameplayTag::RequestGameplayTag(FName("Als.Impact Location.Right Arm")));
	BoneToLocationMap.Add(FName("thigh_l"), FGameplayTag::RequestGameplayTag(FName("Als.Impact Location.Left Leg")));
	BoneToLocationMap.Add(FName("thigh_r"), FGameplayTag::RequestGameplayTag(FName("Als.Impact Location.Right Leg")));
	BoneToLocationMap.Add(FName("calf_l"), FGameplayTag::RequestGameplayTag(FName("Als.Impact Location.Left Leg")));
	BoneToLocationMap.Add(FName("calf_r"), FGameplayTag::RequestGameplayTag(FName("Als.Impact Location.Right Leg")));

	bMapsInitialized = true;
}

void UUWCombatReactionBridge::BeginPlay()
{
	Super::BeginPlay();
	InitializeMaps();

	AActor* Owner = GetOwner();
	if (!Owner) return;

	// Bind to weapon component delegates
	if (UUWWeaponComponent* Weapon = Owner->FindComponentByClass<UUWWeaponComponent>())
	{
		Weapon->OnHitTarget.AddDynamic(this, &ThisClass::OnWeaponHit);
		Weapon->OnDamageDealt.AddDynamic(this, &ThisClass::OnWeaponDamageDealt);
	}

	// Bind to melee component delegates
	if (UUWMeleeAttack* Melee = Owner->FindComponentByClass<UUWMeleeAttack>())
	{
		Melee->OnMeleeHit.AddDynamic(this, &ThisClass::OnMeleeHit);
		Melee->OnDamageDealt.AddDynamic(this, &ThisClass::OnMeleeDamageDealt);
	}
}

FGameplayTag UUWCombatReactionBridge::DamageToStrengthTag(float Damage)
{
	if (Damage >= 50.0f)
		return FGameplayTag::RequestGameplayTag(FName("Als.Action Strength.Heavy"));
	if (Damage >= 20.0f)
		return FGameplayTag::RequestGameplayTag(FName("Als.Action Strength.Medium"));
	return FGameplayTag::RequestGameplayTag(FName("Als.Action Strength.Light"));
}

FGameplayTag UUWCombatReactionBridge::DamageTypeToImpactFormTag(const FGameplayTag& DamageType)
{
	InitializeMaps();
	if (const FGameplayTag* Found = DamageTypeToFormMap.Find(DamageType))
	{
		return *Found;
	}
	return FGameplayTag::RequestGameplayTag(FName("Als.Impact Form.Blunt"));
}

FGameplayTag UUWCombatReactionBridge::BoneToImpactLocationTag(FName BoneName)
{
	InitializeMaps();
	if (const FGameplayTag* Found = BoneToLocationMap.Find(BoneName))
	{
		return *Found;
	}
	return FGameplayTag::RequestGameplayTag(FName("Als.Impact Location.Chest"));
}

void UUWCombatReactionBridge::OnWeaponHit(const FHitResult& HitResult)
{
	if (HitResult.GetActor())
	{
		CachedHitResults.Add(TWeakObjectPtr<AActor>(HitResult.GetActor()), HitResult);
	}
}

void UUWCombatReactionBridge::OnWeaponDamageDealt(AActor* DamagedActor, float DamageAmount,
	const FGameplayTag& DamageType, AActor* Instigator)
{
	const FHitResult* CachedHit = nullptr;
	if (DamagedActor)
	{
		CachedHit = CachedHitResults.Find(TWeakObjectPtr<AActor>(DamagedActor));
	}
	TriggerImpactReaction(DamagedActor, DamageAmount, DamageType, CachedHit);
	CachedHitResults.Remove(TWeakObjectPtr<AActor>(DamagedActor));
}

void UUWCombatReactionBridge::OnMeleeHit(AActor* HitActor, const FHitResult& HitResult, int32 ComboIndex)
{
	if (HitActor)
	{
		CachedHitResults.Add(TWeakObjectPtr<AActor>(HitActor), HitResult);
	}
}

void UUWCombatReactionBridge::OnMeleeDamageDealt(AActor* DamagedActor, float DamageAmount,
	const FGameplayTag& DamageType, AActor* Instigator)
{
	const FHitResult* CachedHit = nullptr;
	if (DamagedActor)
	{
		CachedHit = CachedHitResults.Find(TWeakObjectPtr<AActor>(DamagedActor));
	}
	TriggerImpactReaction(DamagedActor, DamageAmount, DamageType, CachedHit);
	CachedHitResults.Remove(TWeakObjectPtr<AActor>(DamagedActor));
}

void UUWCombatReactionBridge::TriggerImpactReaction(AActor* Victim, float Damage,
	const FGameplayTag& DamageType, const FHitResult* CachedHit)
{
	if (!Victim) return;

	UALSXTImpactReactionComponent* ImpactReaction =
		Victim->FindComponentByClass<UALSXTImpactReactionComponent>();
	if (!ImpactReaction) return;

	FAttackDoubleHitResult Hit;
	Hit.BaseDamage = Damage;
	Hit.Strength = DamageToStrengthTag(Damage);
	Hit.DoubleHitResult.ImpactForm = DamageTypeToImpactFormTag(DamageType);

	if (CachedHit)
	{
		Hit.DoubleHitResult.ImpactLocation = BoneToImpactLocationTag(CachedHit->BoneName);
		Hit.DoubleHitResult.HitResult.HitResult = *CachedHit;
	}
	else
	{
		Hit.DoubleHitResult.ImpactLocation = BoneToImpactLocationTag(FName("spine_03"));
	}

	ImpactReaction->AttackReaction(Hit);
}
