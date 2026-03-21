// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectTypes.h"
#include "UWGameplayEffectContext.generated.h"

/**
 * Extended gameplay effect context for the UW damage pipeline.
 * Carries combat metadata through the GAS pipeline that isn't available
 * in the standard FGameplayEffectContext.
 *
 * Pattern from Aura's FAuraGameplayEffectContext and
 * EternalCrusadeResurrection's damage execution pipeline.
 */
USTRUCT()
struct UWCOMBAT_API FUWGameplayEffectContext : public FGameplayEffectContext
{
	GENERATED_BODY()

public:
	// --- Combat Metadata ---

	/** Whether this hit was a critical hit */
	bool IsCriticalHit() const { return bIsCriticalHit; }
	void SetIsCriticalHit(bool bInCriticalHit) { bIsCriticalHit = bInCriticalHit; }

	/** Whether this hit was blocked */
	bool IsBlockedHit() const { return bIsBlockedHit; }
	void SetIsBlockedHit(bool bInBlockedHit) { bIsBlockedHit = bInBlockedHit; }

	/** Whether this damage is melee (vs ranged) */
	bool IsMeleeDamage() const { return bIsMeleeDamage; }
	void SetIsMeleeDamage(bool bInMelee) { bIsMeleeDamage = bInMelee; }

	/** Whether this damage bypasses shields */
	bool IgnoresShield() const { return bIgnoresShield; }
	void SetIgnoresShield(bool bInIgnoresShield) { bIgnoresShield = bInIgnoresShield; }

	// --- Knockback ---

	/** Knockback impulse to apply on damage */
	FVector GetKnockbackImpulse() const { return KnockbackImpulse; }
	void SetKnockbackImpulse(const FVector& InImpulse) { KnockbackImpulse = InImpulse; }

	/** Death impulse for ragdoll */
	FVector GetDeathImpulse() const { return DeathImpulse; }
	void SetDeathImpulse(const FVector& InImpulse) { DeathImpulse = InImpulse; }

	// --- Radial ---

	/** Whether this is radial (area) damage */
	bool IsRadialDamage() const { return bIsRadialDamage; }
	void SetIsRadialDamage(bool bInRadial) { bIsRadialDamage = bInRadial; }

	FVector GetRadialDamageOrigin() const { return RadialDamageOrigin; }
	void SetRadialDamageOrigin(const FVector& InOrigin) { RadialDamageOrigin = InOrigin; }

	float GetRadialDamageRadius() const { return RadialDamageRadius; }
	void SetRadialDamageRadius(float InRadius) { RadialDamageRadius = InRadius; }

	// --- Damage Type ---

	/** Damage type tag (UW.Damage.Physical, UW.Damage.Fire, etc.) */
	FGameplayTag GetDamageTypeTag() const { return DamageTypeTag; }
	void SetDamageTypeTag(const FGameplayTag& InTag) { DamageTypeTag = InTag; }

	// --- UE Boilerplate ---

	/** Returns the actual struct used for serialization */
	virtual UScriptStruct* GetScriptStruct() const override
	{
		return FUWGameplayEffectContext::StaticStruct();
	}

	/** Creates a copy */
	virtual FUWGameplayEffectContext* Duplicate() const override
	{
		FUWGameplayEffectContext* NewContext = new FUWGameplayEffectContext();
		*NewContext = *this;
		if (GetHitResult())
		{
			NewContext->AddHitResult(*GetHitResult(), true);
		}
		return NewContext;
	}

	/** Custom serialization */
	virtual bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess) override;

protected:
	UPROPERTY()
	bool bIsCriticalHit = false;

	UPROPERTY()
	bool bIsBlockedHit = false;

	UPROPERTY()
	bool bIsMeleeDamage = false;

	UPROPERTY()
	bool bIgnoresShield = false;

	UPROPERTY()
	bool bIsRadialDamage = false;

	UPROPERTY()
	FVector KnockbackImpulse = FVector::ZeroVector;

	UPROPERTY()
	FVector DeathImpulse = FVector::ZeroVector;

	UPROPERTY()
	FVector RadialDamageOrigin = FVector::ZeroVector;

	UPROPERTY()
	float RadialDamageRadius = 0.0f;

	UPROPERTY()
	FGameplayTag DamageTypeTag;
};

template<>
struct TStructOpsTypeTraits<FUWGameplayEffectContext> : public TStructOpsTypeTraitsBase2<FUWGameplayEffectContext>
{
	enum
	{
		WithNetSerializer = true,
		WithCopy = true,
	};
};
