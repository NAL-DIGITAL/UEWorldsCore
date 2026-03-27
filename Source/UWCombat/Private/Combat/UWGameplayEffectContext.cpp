// Copyright NALWorlds Team. All Rights Reserved.

#include "Combat/UWGameplayEffectContext.h"

bool FUWGameplayEffectContext::NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
{
	// Serialize base context
	FGameplayEffectContext::NetSerialize(Ar, Map, bOutSuccess);

	// Pack booleans into a single byte
	uint8 Flags = 0;
	if (Ar.IsSaving())
	{
		if (bIsCriticalHit) Flags |= 1 << 0;
		if (bIsBlockedHit) Flags |= 1 << 1;
		if (bIsMeleeDamage) Flags |= 1 << 2;
		if (bIgnoresShield) Flags |= 1 << 3;
		if (bIsRadialDamage) Flags |= 1 << 4;
		if (!KnockbackImpulse.IsNearlyZero()) Flags |= 1 << 5;
		if (!DeathImpulse.IsNearlyZero()) Flags |= 1 << 6;
		if (DamageTypeTag.IsValid()) Flags |= 1 << 7;
	}

	Ar << Flags;

	if (Ar.IsLoading())
	{
		// Zero out ALL conditional fields first to prevent stale data from previous
		// uses persisting when their flag is absent in this deserialization.
		KnockbackImpulse = FVector::ZeroVector;
		DeathImpulse = FVector::ZeroVector;
		bIsRadialDamage = false;
		RadialDamageOrigin = FVector::ZeroVector;
		RadialDamageRadius = 0.0f;
		DamageTypeTag = FGameplayTag();

		bIsCriticalHit = (Flags & (1 << 0)) != 0;
		bIsBlockedHit = (Flags & (1 << 1)) != 0;
		bIsMeleeDamage = (Flags & (1 << 2)) != 0;
		bIgnoresShield = (Flags & (1 << 3)) != 0;
		bIsRadialDamage = (Flags & (1 << 4)) != 0;
	}

	// Conditionally serialize vectors (save bandwidth)
	if (Flags & (1 << 5))
	{
		Ar << KnockbackImpulse;
	}
	if (Flags & (1 << 6))
	{
		Ar << DeathImpulse;
	}

	// Radial damage
	if (bIsRadialDamage)
	{
		Ar << RadialDamageOrigin;
		Ar << RadialDamageRadius;
	}

	// Damage type tag
	if (Flags & (1 << 7))
	{
		DamageTypeTag.NetSerialize(Ar, Map, bOutSuccess);
	}

	bOutSuccess = true;
	return true;
}
