// Copyright NALWorlds Team. All Rights Reserved.

#include "Crowd/UWFormationComponent.h"

#include "Crowd/UWCrowdComponent.h"
#include "Crowd/UWCrowdSubsystem.h"

#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"

UUWFormationComponent::UUWFormationComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWFormationComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const UWorld* World = GetWorld())
	{
		if (UUWCrowdSubsystem* Sys = World->GetSubsystem<UUWCrowdSubsystem>())
		{
			Sys->RegisterFormation(this);
		}
	}
}

void UUWFormationComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		if (UUWCrowdSubsystem* Sys = World->GetSubsystem<UUWCrowdSubsystem>())
		{
			Sys->UnregisterFormation(this);
		}
	}

	// Detach members from us before going down so we don't leak weak->dangling.
	for (const TWeakObjectPtr<AActor>& WeakMember : Members)
	{
		if (AActor* Member = WeakMember.Get())
		{
			if (UUWCrowdComponent* Crowd = Member->FindComponentByClass<UUWCrowdComponent>())
			{
				if (Crowd->GetFormationOwner() == this)
				{
					Crowd->ClearFormationSlot();
				}
			}
		}
	}
	Members.Reset();

	Super::EndPlay(EndPlayReason);
}

void UUWFormationComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                          FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

#if WITH_EDITOR
	if (bDrawDebug)
	{
		DrawDebugFormation();
	}
#endif
}

// ===== Roster =====

void UUWFormationComponent::AddMember(AActor* Member)
{
	if (!Member)
	{
		return;
	}
	// Already a member?
	for (const TWeakObjectPtr<AActor>& WeakMember : Members)
	{
		if (WeakMember.Get() == Member)
		{
			return;
		}
	}

	Members.Add(Member);
	RefreshMemberList();

	if (bHasActiveCommand)
	{
		RebroadcastSlots();
	}
}

void UUWFormationComponent::RemoveMember(AActor* Member)
{
	if (!Member)
	{
		return;
	}
	Members.RemoveAll([Member](const TWeakObjectPtr<AActor>& Weak)
	{
		return !Weak.IsValid() || Weak.Get() == Member;
	});

	if (UUWCrowdComponent* Crowd = Member->FindComponentByClass<UUWCrowdComponent>())
	{
		if (Crowd->GetFormationOwner() == this)
		{
			Crowd->ClearFormationSlot();
		}
	}

	RefreshMemberList();
	if (bHasActiveCommand)
	{
		RebroadcastSlots();
	}
}

void UUWFormationComponent::ClearMembers()
{
	for (const TWeakObjectPtr<AActor>& WeakMember : Members)
	{
		if (AActor* Member = WeakMember.Get())
		{
			if (UUWCrowdComponent* Crowd = Member->FindComponentByClass<UUWCrowdComponent>())
			{
				if (Crowd->GetFormationOwner() == this)
				{
					Crowd->ClearFormationSlot();
				}
			}
		}
	}
	Members.Reset();
}

int32 UUWFormationComponent::GetMemberCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AActor>& Weak : Members)
	{
		if (Weak.IsValid())
		{
			++Count;
		}
	}
	return Count;
}

TArray<AActor*> UUWFormationComponent::GetMembers() const
{
	TArray<AActor*> Out;
	Out.Reserve(Members.Num());
	for (const TWeakObjectPtr<AActor>& Weak : Members)
	{
		if (AActor* Actor = Weak.Get())
		{
			Out.Add(Actor);
		}
	}
	return Out;
}

// ===== Configuration =====

void UUWFormationComponent::SetFormationType(EUWCrowdFormationType InType)
{
	if (FormationType == InType)
	{
		return;
	}
	FormationType = InType;
	if (bHasActiveCommand)
	{
		RebroadcastSlots();
	}
}

void UUWFormationComponent::SetFormationSpacing(float InSpacing)
{
	FormationSpacing = FMath::Max(10.f, InSpacing);
	if (bHasActiveCommand)
	{
		RebroadcastSlots();
	}
}

// ===== Slot math =====

FVector UUWFormationComponent::GetSlotLocation(int32 SlotIndex, FVector Origin, FRotator FacingDir) const
{
	if (SlotIndex < 0)
	{
		return Origin;
	}

	// Local axes: Forward / Right derived from FacingDir.
	const FVector Forward = FacingDir.Vector();
	const FVector Right   = FRotationMatrix(FacingDir).GetUnitAxis(EAxis::Y);

	const float S = FormationSpacing;
	FVector LocalOffset = FVector::ZeroVector;

	switch (FormationType)
	{
	case EUWCrowdFormationType::Line:
	{
		// Side-by-side along Right axis, centered on Origin.
		// Slot 0 → right of center, slot 1 → left, alternating.
		const int32 Half = SlotIndex / 2;
		const float Sign = (SlotIndex % 2 == 0) ? +1.f : -1.f;
		LocalOffset = Right * (Sign * S * (Half + (SlotIndex == 0 ? 0.f : 1.f)));
		// Slot 0 sits exactly on Origin so the formation has a clean leader.
		if (SlotIndex == 0)
		{
			LocalOffset = FVector::ZeroVector;
		}
		break;
	}
	case EUWCrowdFormationType::Wedge:
	{
		// V-shape pointing along Forward. Slot 0 at the tip, then alternating left/right rows.
		const int32 Row = (SlotIndex + 1) / 2;
		const float Sign = (SlotIndex % 2 == 0) ? -1.f : +1.f;
		LocalOffset = -Forward * (Row * S) + Right * (Sign * Row * S * 0.7f);
		if (SlotIndex == 0)
		{
			LocalOffset = FVector::ZeroVector;
		}
		break;
	}
	case EUWCrowdFormationType::Box:
	{
		// Square grid. Width = ceil(sqrt(N)) — but we don't know N here, so
		// approximate from index. Use ceil(sqrt(SlotIndex+1)) bracket.
		const int32 Side = FMath::Max(1, FMath::CeilToInt(FMath::Sqrt(static_cast<float>(SlotIndex + 1))));
		const int32 Row  = SlotIndex / Side;
		const int32 Col  = SlotIndex % Side;
		const float CenterOffset = (Side - 1) * 0.5f * S;
		LocalOffset = Forward * (-Row * S) + Right * (Col * S - CenterOffset);
		break;
	}
	case EUWCrowdFormationType::Column:
	{
		// Single-file marching column, slot 0 in front.
		LocalOffset = -Forward * (SlotIndex * S);
		break;
	}
	case EUWCrowdFormationType::Free:
	default:
	{
		// No structured offset — slot 0 = origin, others scattered in a ring.
		if (SlotIndex == 0)
		{
			LocalOffset = FVector::ZeroVector;
		}
		else
		{
			const float Angle = (SlotIndex * 137.5f); // golden-ish angle
			const float Radius = S * (1.f + 0.1f * SlotIndex);
			LocalOffset = FVector(
				FMath::Cos(FMath::DegreesToRadians(Angle)) * Radius,
				FMath::Sin(FMath::DegreesToRadians(Angle)) * Radius,
				0.f
			);
		}
		break;
	}
	}

	return Origin + LocalOffset;
}

FVector UUWFormationComponent::GetSlotLocationCurrent(int32 SlotIndex) const
{
	return GetSlotLocation(SlotIndex, LastDestination, LastFacing);
}

// ===== Movement =====

void UUWFormationComponent::MoveAll(FVector Dest, FRotator FacingDir)
{
	LastDestination = Dest;
	LastFacing = FacingDir;
	bHasActiveCommand = true;
	RebroadcastSlots();
}

void UUWFormationComponent::HaltAll()
{
	bHasActiveCommand = false;
	for (const TWeakObjectPtr<AActor>& WeakMember : Members)
	{
		AActor* Member = WeakMember.Get();
		if (!Member)
		{
			continue;
		}
		if (UUWCrowdComponent* Crowd = Member->FindComponentByClass<UUWCrowdComponent>())
		{
			Crowd->ClearCrowdGoal();
		}
	}
}

// ===== Internals =====

void UUWFormationComponent::RefreshMemberList()
{
	// Compact dead refs and assign each surviving member its slot index.
	int32 Slot = 0;
	for (int32 i = Members.Num() - 1; i >= 0; --i)
	{
		if (!Members[i].IsValid())
		{
			Members.RemoveAt(i);
		}
	}
	for (int32 i = 0; i < Members.Num(); ++i)
	{
		AActor* Member = Members[i].Get();
		if (!Member)
		{
			continue;
		}
		if (UUWCrowdComponent* Crowd = Member->FindComponentByClass<UUWCrowdComponent>())
		{
			Crowd->SetFormationSlot(Slot, this);
		}
		++Slot;
	}
}

void UUWFormationComponent::RebroadcastSlots()
{
	for (int32 i = 0; i < Members.Num(); ++i)
	{
		AActor* Member = Members[i].Get();
		if (!Member)
		{
			continue;
		}
		if (UUWCrowdComponent* Crowd = Member->FindComponentByClass<UUWCrowdComponent>())
		{
			const FVector SlotPos = GetSlotLocation(i, LastDestination, LastFacing);
			Crowd->SetCrowdGoal(SlotPos);
		}
	}
}

#if WITH_EDITOR
void UUWFormationComponent::DrawDebugFormation() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const int32 SlotCount = FMath::Max(Members.Num(), 1);
	for (int32 i = 0; i < SlotCount; ++i)
	{
		const FVector SlotPos = GetSlotLocation(i, LastDestination, LastFacing);
		DrawDebugSphere(World, SlotPos, 30.f, 8, FColor::Cyan, false, 0.0f);
		if (i > 0)
		{
			const FVector PrevPos = GetSlotLocation(i - 1, LastDestination, LastFacing);
			DrawDebugLine(World, PrevPos, SlotPos, FColor::Cyan, false, 0.0f, 0, 1.f);
		}
	}

	DrawDebugDirectionalArrow(
		World,
		LastDestination,
		LastDestination + LastFacing.Vector() * 200.f,
		60.f, FColor::Yellow, false, 0.0f, 0, 2.f);
}
#endif
