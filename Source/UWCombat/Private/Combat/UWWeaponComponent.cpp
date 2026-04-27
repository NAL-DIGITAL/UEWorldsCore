// Copyright NALWorlds Team. All Rights Reserved.

#include "Combat/UWWeaponComponent.h"
#include "Combat/UWWeaponData.h"
#include "Combat/UWProjectile.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"
#include "Core/UWGameplayTags.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "CollisionQueryParams.h"

UUWWeaponComponent::UUWWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWWeaponComponent::BeginPlay()
{
	Super::BeginPlay();

	// Initialize state for whatever is currently equipped
	if (UUWWeaponData* Data = GetCurrentWeaponData())
	{
		InitializeWeaponState(Data);
	}
}

void UUWWeaponComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Guard against GetWorld() returning null during level transition or editor shutdown
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FireTimerHandle);
		World->GetTimerManager().ClearTimer(ReloadTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void UUWWeaponComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWWeaponComponent, CurrentSlot);
	DOREPLIFETIME(UUWWeaponComponent, CurrentWeaponState);
}

// ========================================================================
// Public API
// ========================================================================

void UUWWeaponComponent::StartFire()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Client sends RPC, server performs fire
	if (!Owner->HasAuthority())
	{
		ServerStartFire();
		return;
	}

	bWantsToFire = true;

	if (!CanFire())
	{
		return;
	}

	UUWWeaponData* WeaponData = GetCurrentWeaponData();
	if (!WeaponData)
	{
		return;
	}

	const float FireInterval = 1.0f / FMath::Max(WeaponData->Stats.FireRate, 0.01f);

	switch (WeaponData->FireMode)
	{
	case EUWFireMode::Single:
		Fire();
		break;

	case EUWFireMode::Burst:
		BurstShotsRemaining = WeaponData->Stats.BurstCount;
		Fire();
		if (BurstShotsRemaining > 0)
		{
			GetWorld()->GetTimerManager().SetTimer(
				FireTimerHandle, this, &UUWWeaponComponent::OnFireTimer,
				FireInterval, true);
		}
		break;

	case EUWFireMode::Auto:
		Fire();
		GetWorld()->GetTimerManager().SetTimer(
			FireTimerHandle, this, &UUWWeaponComponent::OnFireTimer,
			FireInterval, true);
		break;
	}
}

void UUWWeaponComponent::StopFire()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	if (!Owner->HasAuthority())
	{
		ServerStopFire();
		return;
	}

	bWantsToFire = false;
	CurrentWeaponState.bIsFiring = false;
	GetWorld()->GetTimerManager().ClearTimer(FireTimerHandle);
	BurstShotsRemaining = 0;
}

void UUWWeaponComponent::Reload()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	if (!Owner->HasAuthority())
	{
		ServerReload();
		return;
	}

	if (CurrentWeaponState.bIsReloading)
	{
		return;
	}

	UUWWeaponData* WeaponData = GetCurrentWeaponData();
	if (!WeaponData)
	{
		return;
	}

	// Nothing to reload if magazine is full or no reserve ammo
	if (CurrentWeaponState.CurrentAmmo >= WeaponData->Stats.MagazineSize)
	{
		return;
	}

	if (CurrentWeaponState.ReserveAmmo <= 0)
	{
		return;
	}

	// Cancel any firing
	StopFire();

	CurrentWeaponState.bIsReloading = true;
	CurrentWeaponState.ReloadStartTime = GetWorld()->GetTimeSeconds();

	OnReloadStart.Broadcast();

	GetWorld()->GetTimerManager().SetTimer(
		ReloadTimerHandle, this, &UUWWeaponComponent::HandleReloadComplete,
		WeaponData->Stats.ReloadTime, false);
}

void UUWWeaponComponent::SwitchWeapon(EUWWeaponSlot Slot)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	if (!Owner->HasAuthority())
	{
		ServerSwitchWeapon(Slot);
		return;
	}

	if (Slot == CurrentSlot)
	{
		return;
	}

	if (!EquippedWeapons.Contains(Slot) || EquippedWeapons[Slot] == nullptr)
	{
		return;
	}

	// Cancel any ongoing actions
	StopFire();
	if (CurrentWeaponState.bIsReloading)
	{
		CurrentWeaponState.bIsReloading = false;
		GetWorld()->GetTimerManager().ClearTimer(ReloadTimerHandle);
	}

	CurrentSlot = Slot;
	InitializeWeaponState(EquippedWeapons[Slot]);

	OnWeaponSwitched.Broadcast(Slot);
}

void UUWWeaponComponent::EquipWeapon(EUWWeaponSlot Slot, UUWWeaponData* Data)
{
	if (!Data)
	{
		return;
	}

	EquippedWeapons.Add(Slot, Data);

	// If equipping into the current slot, re-initialize state
	if (Slot == CurrentSlot)
	{
		InitializeWeaponState(Data);
	}
}

void UUWWeaponComponent::UnequipWeapon(EUWWeaponSlot Slot)
{
	if (Slot == CurrentSlot)
	{
		StopFire();
		if (CurrentWeaponState.bIsReloading)
		{
			CurrentWeaponState.bIsReloading = false;
			GetWorld()->GetTimerManager().ClearTimer(ReloadTimerHandle);
		}
	}

	EquippedWeapons.Remove(Slot);

	if (Slot == CurrentSlot)
	{
		CurrentWeaponState = FUWWeaponState();
		OnAmmoChanged.Broadcast(0, 0);
	}
}

FUWWeaponStats UUWWeaponComponent::GetCurrentWeaponStats() const
{
	if (const UUWWeaponData* Data = GetCurrentWeaponData())
	{
		return Data->Stats;
	}
	return FUWWeaponStats();
}

UUWWeaponData* UUWWeaponComponent::GetCurrentWeaponData() const
{
	if (const TObjectPtr<UUWWeaponData>* Found = EquippedWeapons.Find(CurrentSlot))
	{
		return *Found;
	}
	return nullptr;
}

bool UUWWeaponComponent::CanFire() const
{
	if (CurrentWeaponState.bIsReloading)
	{
		return false;
	}

	if (CurrentWeaponState.CurrentAmmo <= 0)
	{
		return false;
	}

	const UUWWeaponData* WeaponData = GetCurrentWeaponData();
	if (!WeaponData)
	{
		return false;
	}

	// Enforce fire rate
	const float FireInterval = 1.0f / FMath::Max(WeaponData->Stats.FireRate, 0.01f);
	const float CurrentTime = GetWorld()->GetTimeSeconds();
	if ((CurrentTime - CurrentWeaponState.LastFireTime) < FireInterval)
	{
		return false;
	}

	return true;
}

// ========================================================================
// Server RPCs
// ========================================================================

bool UUWWeaponComponent::ServerStartFire_Validate()
{
	// No payload — accept on the validator and let _Implementation enforce fire-rate.
	return true;
}

void UUWWeaponComponent::ServerStartFire_Implementation()
{
	// SECURITY: enforce server-side fire rate. Allow ~10% leeway to absorb network jitter.
	// A cheat client can spam this RPC to fire faster than its weapon's FireRate.
	const FUWWeaponStats Stats = GetCurrentWeaponStats();
	const float FireRate = FMath::Max(Stats.FireRate, 0.01f);
	const float MinInterval = (1.0f / FireRate) * 0.9f;
	if (UWorld* World = GetWorld())
	{
		const float Now = World->GetTimeSeconds();
		if ((Now - LastServerFireTime) < MinInterval)
		{
			// Rate-violation: silently drop the request.
			return;
		}
		LastServerFireTime = Now;
	}
	StartFire();
}

void UUWWeaponComponent::ServerStopFire_Implementation()
{
	StopFire();
}

void UUWWeaponComponent::ServerReload_Implementation()
{
	Reload();
}

bool UUWWeaponComponent::ServerSwitchWeapon_Validate(EUWWeaponSlot Slot)
{
	// EUWWeaponSlot has 4 valid entries (Primary..Special). Reject anything else.
	const uint8 Raw = static_cast<uint8>(Slot);
	const uint8 MaxValid = static_cast<uint8>(EUWWeaponSlot::Special);
	return Raw <= MaxValid;
}

void UUWWeaponComponent::ServerSwitchWeapon_Implementation(EUWWeaponSlot Slot)
{
	// SECURITY: ensure the requested slot actually has a weapon equipped.
	// Without this, a client could "switch" to a weapon that was never granted.
	if (!EquippedWeapons.Contains(Slot) || EquippedWeapons[Slot] == nullptr)
	{
		return;
	}
	SwitchWeapon(Slot);
}

// ========================================================================
// Replication Callbacks
// ========================================================================

void UUWWeaponComponent::OnRep_CurrentSlot()
{
	OnWeaponSwitched.Broadcast(CurrentSlot);
}

void UUWWeaponComponent::OnRep_WeaponState()
{
	OnAmmoChanged.Broadcast(CurrentWeaponState.CurrentAmmo, CurrentWeaponState.ReserveAmmo);
}

// ========================================================================
// Internal Firing
// ========================================================================

void UUWWeaponComponent::Fire()
{
	if (!CanFire())
	{
		StopFire();
		return;
	}

	UUWWeaponData* WeaponData = GetCurrentWeaponData();
	if (!WeaponData)
	{
		return;
	}

	// Consume ammo
	CurrentWeaponState.CurrentAmmo = FMath::Max(CurrentWeaponState.CurrentAmmo - 1, 0);
	CurrentWeaponState.LastFireTime = GetWorld()->GetTimeSeconds();
	CurrentWeaponState.bIsFiring = true;

	// Execute weapon type specific logic
	switch (WeaponData->WeaponType)
	{
	case EUWWeaponType::Hitscan:
		PerformHitscan();
		break;

	case EUWWeaponType::Projectile:
		SpawnProjectile();
		break;

	case EUWWeaponType::Melee:
		PerformMelee();
		break;

	case EUWWeaponType::Beam:
		// Beam uses hitscan trace each frame; for a single shot we trace once
		PerformHitscan();
		break;
	}

	ApplyRecoil();

	// Broadcast events
	OnFired.Broadcast();
	K2_OnFired();
	OnAmmoChanged.Broadcast(CurrentWeaponState.CurrentAmmo, CurrentWeaponState.ReserveAmmo);

	// Decrement burst counter
	if (WeaponData->FireMode == EUWFireMode::Burst)
	{
		BurstShotsRemaining--;
		if (BurstShotsRemaining <= 0)
		{
			GetWorld()->GetTimerManager().ClearTimer(FireTimerHandle);
			CurrentWeaponState.bIsFiring = false;
		}
	}

	// Auto-reload if magazine is empty
	if (CurrentWeaponState.CurrentAmmo <= 0 && CurrentWeaponState.ReserveAmmo > 0)
	{
		StopFire();
		Reload();
	}
}

void UUWWeaponComponent::OnFireTimer()
{
	const UUWWeaponData* WeaponData = GetCurrentWeaponData();
	if (!WeaponData)
	{
		StopFire();
		return;
	}

	if (WeaponData->FireMode == EUWFireMode::Auto && !bWantsToFire)
	{
		StopFire();
		return;
	}

	Fire();
}

void UUWWeaponComponent::PerformHitscan()
{
	const UUWWeaponData* WeaponData = GetCurrentWeaponData();
	if (!WeaponData)
	{
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	if (!GetViewPoint(ViewLocation, ViewRotation))
	{
		return;
	}

	FVector TraceDirection = ApplySpread(ViewRotation.Vector(), WeaponData->Stats.Spread);
	FVector TraceEnd = ViewLocation + TraceDirection * WeaponData->Stats.Range;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(GetOwner());
	QueryParams.bTraceComplex = true;
	QueryParams.bReturnPhysicalMaterial = true;

	FHitResult HitResult;
	bool bHit = GetWorld()->LineTraceSingleByChannel(
		HitResult,
		ViewLocation,
		TraceEnd,
		ECC_Visibility,
		QueryParams);

	if (bHit && HitResult.GetActor())
	{
		float DamageAmount = WeaponData->Stats.Damage;

		// Check for headshot by bone name (case-insensitive against configurable list)
		if (HitResult.BoneName != NAME_None)
		{
			const FString HitBoneStr = HitResult.BoneName.ToString();
			for (const FName& HeadBone : HeadBoneNames)
			{
				if (HitBoneStr.Equals(HeadBone.ToString(), ESearchCase::IgnoreCase))
				{
					DamageAmount *= WeaponData->Stats.HeadshotMultiplier;
					break;
				}
			}
		}

		FGameplayTag DmgType = WeaponData->Stats.DamageType.IsValid()
			? WeaponData->Stats.DamageType
			: UWTags::Damage_Physical.GetTag();

		ApplyDamageToHitActor(HitResult.GetActor(), DamageAmount, HitResult, DmgType);

		OnHitTarget.Broadcast(HitResult);
		K2_OnHit(HitResult);
	}
}

void UUWWeaponComponent::SpawnProjectile()
{
	const UUWWeaponData* WeaponData = GetCurrentWeaponData();
	if (!WeaponData)
	{
		return;
	}

	UClass* ProjClass = WeaponData->ProjectileClass.Get();
	if (!ProjClass)
	{
		// Try synchronous load
		ProjClass = WeaponData->ProjectileClass.LoadSynchronous();
		if (!ProjClass)
		{
			return;
		}
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	if (!GetViewPoint(ViewLocation, ViewRotation))
	{
		return;
	}

	FVector SpawnDirection = ApplySpread(ViewRotation.Vector(), WeaponData->Stats.Spread);
	FRotator SpawnRotation = SpawnDirection.Rotation();

	// Spawn slightly in front of the view point
	FVector SpawnLocation = ViewLocation + ViewRotation.Vector() * 50.0f;

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = GetOwner();
	SpawnParams.Instigator = Cast<APawn>(GetOwner());
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AUWProjectile* Projectile = GetWorld()->SpawnActor<AUWProjectile>(
		ProjClass, SpawnLocation, SpawnRotation, SpawnParams);

	if (Projectile)
	{
		// Set the instigator controller
		APawn* OwnerPawn = Cast<APawn>(GetOwner());
		if (OwnerPawn)
		{
			Projectile->InstigatorController = OwnerPawn->GetController();
		}

		Projectile->Damage = WeaponData->Stats.Damage;
		Projectile->DamageType = WeaponData->Stats.DamageType.IsValid()
			? WeaponData->Stats.DamageType
			: UWTags::Damage_Physical.GetTag();

		Projectile->InitVelocity(SpawnDirection);
	}
}

void UUWWeaponComponent::PerformMelee()
{
	const UUWWeaponData* WeaponData = GetCurrentWeaponData();
	if (!WeaponData)
	{
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	if (!GetViewPoint(ViewLocation, ViewRotation))
	{
		return;
	}

	FVector SweepStart = ViewLocation;
	FVector SweepEnd = ViewLocation + ViewRotation.Vector() * WeaponData->Stats.Range;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(GetOwner());
	QueryParams.bTraceComplex = false;

	FCollisionShape SweepShape = FCollisionShape::MakeSphere(50.0f);

	TArray<FHitResult> HitResults;
	bool bHit = GetWorld()->SweepMultiByChannel(
		HitResults,
		SweepStart,
		SweepEnd,
		FQuat::Identity,
		ECC_Visibility,
		SweepShape,
		QueryParams);

	if (bHit)
	{
		TSet<AActor*> AlreadyHit;
		FGameplayTag DmgType = WeaponData->Stats.DamageType.IsValid()
			? WeaponData->Stats.DamageType
			: UWTags::Damage_Physical.GetTag();

		for (const FHitResult& Hit : HitResults)
		{
			AActor* HitActor = Hit.GetActor();
			if (!HitActor || AlreadyHit.Contains(HitActor))
			{
				continue;
			}

			AlreadyHit.Add(HitActor);

			float DamageAmount = WeaponData->Stats.Damage;
			if (Hit.BoneName != NAME_None)
			{
				const FString HitBoneStr = Hit.BoneName.ToString();
				for (const FName& HeadBone : HeadBoneNames)
				{
					if (HitBoneStr.Equals(HeadBone.ToString(), ESearchCase::IgnoreCase))
					{
						DamageAmount *= WeaponData->Stats.HeadshotMultiplier;
						break;
					}
				}
			}

			ApplyDamageToHitActor(HitActor, DamageAmount, Hit, DmgType);

			OnHitTarget.Broadcast(Hit);
			K2_OnHit(Hit);
		}
	}
}

void UUWWeaponComponent::ApplyRecoil()
{
	const UUWWeaponData* WeaponData = GetCurrentWeaponData();
	if (!WeaponData)
	{
		return;
	}

	APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!OwnerPawn)
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(OwnerPawn->GetController());
	if (!PC)
	{
		return;
	}

	// Randomize recoil slightly for feel
	const float PitchRecoil = -FMath::Abs(WeaponData->Stats.RecoilPitch) * FMath::FRandRange(0.8f, 1.2f);
	const float YawRecoil = WeaponData->Stats.RecoilYaw * FMath::FRandRange(-1.0f, 1.0f);

	PC->AddPitchInput(PitchRecoil);
	PC->AddYawInput(YawRecoil);
}

void UUWWeaponComponent::HandleReloadComplete()
{
	UUWWeaponData* WeaponData = GetCurrentWeaponData();
	if (!WeaponData)
	{
		CurrentWeaponState.bIsReloading = false;
		return;
	}

	const int32 AmmoNeeded = WeaponData->Stats.MagazineSize - CurrentWeaponState.CurrentAmmo;
	const int32 AmmoToLoad = FMath::Min(AmmoNeeded, CurrentWeaponState.ReserveAmmo);

	CurrentWeaponState.CurrentAmmo += AmmoToLoad;
	CurrentWeaponState.ReserveAmmo -= AmmoToLoad;
	CurrentWeaponState.bIsReloading = false;

	OnReloadEnd.Broadcast();
	OnAmmoChanged.Broadcast(CurrentWeaponState.CurrentAmmo, CurrentWeaponState.ReserveAmmo);
}

bool UUWWeaponComponent::GetViewPoint(FVector& OutLocation, FRotator& OutRotation) const
{
	APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!OwnerPawn)
	{
		return false;
	}

	AController* Controller = OwnerPawn->GetController();
	if (!Controller)
	{
		return false;
	}

	Controller->GetPlayerViewPoint(OutLocation, OutRotation);
	return true;
}

FVector UUWWeaponComponent::ApplySpread(const FVector& Direction, float SpreadAngle) const
{
	if (SpreadAngle <= 0.0f)
	{
		return Direction;
	}

	// Convert half-angle to radians and apply random cone spread
	const float HalfAngleRad = FMath::DegreesToRadians(SpreadAngle);
	return FMath::VRandCone(Direction, HalfAngleRad);
}

void UUWWeaponComponent::ApplyDamageToHitActor(AActor* HitActor, float DamageAmount, const FHitResult& HitResult, const FGameplayTag& DmgType)
{
	if (!HitActor)
	{
		return;
	}

	// Prefer the IUWDamageable interface
	if (HitActor->GetClass()->ImplementsInterface(UUWDamageable::StaticClass()))
	{
		FUWDamageContext Context;
		Context.Instigator = GetOwner();
		Context.DamageCauser = GetOwner();
		Context.BaseDamage = DamageAmount;
		Context.DamageType = DmgType;
		Context.HitBone = HitResult.BoneName;
		Context.HitLocation = HitResult.ImpactPoint;
		Context.HitNormal = HitResult.ImpactNormal;

		IUWDamageable::Execute_ApplyDamage(HitActor, Context);
	}
	else
	{
		// Fallback to UE built-in damage
		APawn* OwnerPawn = Cast<APawn>(GetOwner());
		AController* InstigatorController = OwnerPawn ? OwnerPawn->GetController() : nullptr;

		UGameplayStatics::ApplyPointDamage(
			HitActor,
			DamageAmount,
			HitResult.ImpactNormal,
			HitResult,
			InstigatorController,
			GetOwner(),
			nullptr);
	}

	// Broadcast damage-dealt event for AI, scoring, and other systems
	OnDamageDealt.Broadcast(HitActor, DamageAmount, DmgType, GetOwner());
}

void UUWWeaponComponent::InitializeWeaponState(UUWWeaponData* WeaponData)
{
	if (!WeaponData)
	{
		CurrentWeaponState = FUWWeaponState();
		return;
	}

	CurrentWeaponState.CurrentAmmo = WeaponData->Stats.MagazineSize;
	CurrentWeaponState.ReserveAmmo = WeaponData->MaxAmmo;
	CurrentWeaponState.bIsReloading = false;
	CurrentWeaponState.bIsFiring = false;
	CurrentWeaponState.LastFireTime = 0.0f;
	CurrentWeaponState.ReloadStartTime = 0.0f;

	// NOTE: Do NOT write to WeaponData->Stats.DamageType here — the data asset is shared
	// across all weapon instances. Effective damage type is computed at use-time in
	// PerformHitscan(), SpawnProjectile(), and PerformMelee() with a fallback to
	// UWTags::Damage_Physical when the data asset doesn't specify one.

	OnAmmoChanged.Broadcast(CurrentWeaponState.CurrentAmmo, CurrentWeaponState.ReserveAmmo);
}
