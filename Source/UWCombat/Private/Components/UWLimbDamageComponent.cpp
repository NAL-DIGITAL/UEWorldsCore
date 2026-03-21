// Copyright NALWorlds Team. All Rights Reserved.

#include "Components/UWLimbDamageComponent.h"

UUWLimbDamageComponent::UUWLimbDamageComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWLimbDamageComponent::BeginPlay()
{
	Super::BeginPlay();

	if (Limbs.Num() == 0)
	{
		InitializeDefaultLimbs();
	}
	BuildBoneLookup();
}

void UUWLimbDamageComponent::InitializeDefaultLimbs()
{
	auto AddLimb = [this](EUWLimbRegion Region, float DamageMult, int32 Threshold, const TArray<FName>& Bones, FName Profile)
	{
		FUWLimbState Limb;
		Limb.Region = Region;
		Limb.DamageMultiplier = DamageMult;
		Limb.IncapacitateThreshold = Threshold;
		Limb.BoneNames = Bones;
		Limb.PhysicalAnimProfile = Profile;
		Limbs.Add(Limb);
	};

	AddLimb(EUWLimbRegion::Head, 2.0f, 2, {TEXT("head"), TEXT("neck_01")}, TEXT("Head"));
	AddLimb(EUWLimbRegion::Torso, 1.0f, 8, {TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("spine_04"), TEXT("spine_05")}, TEXT("Torso"));
	AddLimb(EUWLimbRegion::LeftArm, 0.8f, 4, {TEXT("clavicle_l"), TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l")}, TEXT("LeftArm"));
	AddLimb(EUWLimbRegion::RightArm, 0.8f, 4, {TEXT("clavicle_r"), TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r")}, TEXT("RightArm"));
	AddLimb(EUWLimbRegion::LeftLeg, 0.9f, 5, {TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l")}, TEXT("LeftLeg"));
	AddLimb(EUWLimbRegion::RightLeg, 0.9f, 5, {TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r")}, TEXT("RightLeg"));
}

void UUWLimbDamageComponent::BuildBoneLookup()
{
	BoneToLimbIndex.Empty();
	for (int32 i = 0; i < Limbs.Num(); i++)
	{
		for (const FName& BoneName : Limbs[i].BoneNames)
		{
			BoneToLimbIndex.Add(BoneName, i);
		}
	}
}

float UUWLimbDamageComponent::ProcessBoneHit(FName BoneName, float BaseDamage, FVector HitLocation, AActor* DamageInstigator)
{
	EUWLimbRegion Region = GetLimbForBone(BoneName);
	int32 LimbIndex = FindLimbIndex(Region);

	float Multiplier = 1.0f;

	if (LimbIndex >= 0)
	{
		FUWLimbState& Limb = Limbs[LimbIndex];
		Multiplier = Limb.DamageMultiplier;
		Limb.HitCount++;

		// Check incapacitation
		if (!Limb.bIncapacitated && Limb.HitCount >= Limb.IncapacitateThreshold)
		{
			Limb.bIncapacitated = true;
			OnLimbIncapacitated.Broadcast(Region);
		}
	}

	EUWHitDirection Direction = GetHitDirection(HitLocation, DamageInstigator);
	OnLimbHit.Broadcast(Region, Direction, BaseDamage * Multiplier, BoneName);

	return Multiplier;
}

EUWLimbRegion UUWLimbDamageComponent::GetLimbForBone(FName BoneName) const
{
	if (const int32* Index = BoneToLimbIndex.Find(BoneName))
	{
		return Limbs[*Index].Region;
	}
	return EUWLimbRegion::Torso; // Default to torso for unknown bones
}

EUWHitDirection UUWLimbDamageComponent::GetHitDirection(FVector HitLocation, AActor* DamageInstigator) const
{
	AActor* Owner = GetOwner();
	if (!Owner || !DamageInstigator)
	{
		return EUWHitDirection::Front;
	}

	FVector ToInstigator = (DamageInstigator->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D();
	FVector Forward = Owner->GetActorForwardVector().GetSafeNormal2D();
	FVector Right = Owner->GetActorRightVector().GetSafeNormal2D();

	float DotForward = FVector::DotProduct(ToInstigator, Forward);
	float DotRight = FVector::DotProduct(ToInstigator, Right);

	// Determine quadrant
	if (FMath::Abs(DotForward) > FMath::Abs(DotRight))
	{
		return DotForward > 0.0f ? EUWHitDirection::Front : EUWHitDirection::Back;
	}
	else
	{
		return DotRight > 0.0f ? EUWHitDirection::Right : EUWHitDirection::Left;
	}
}

bool UUWLimbDamageComponent::IsLimbIncapacitated(EUWLimbRegion Region) const
{
	int32 Index = FindLimbIndex(Region);
	return Index >= 0 && Limbs[Index].bIncapacitated;
}

int32 UUWLimbDamageComponent::GetLimbHitCount(EUWLimbRegion Region) const
{
	int32 Index = FindLimbIndex(Region);
	return Index >= 0 ? Limbs[Index].HitCount : 0;
}

bool UUWLimbDamageComponent::GetLimbState(EUWLimbRegion Region, FUWLimbState& OutState) const
{
	int32 Index = FindLimbIndex(Region);
	if (Index >= 0)
	{
		OutState = Limbs[Index];
		return true;
	}
	return false;
}

int32 UUWLimbDamageComponent::FindLimbIndex(EUWLimbRegion Region) const
{
	for (int32 i = 0; i < Limbs.Num(); i++)
	{
		if (Limbs[i].Region == Region)
		{
			return i;
		}
	}
	return -1;
}
