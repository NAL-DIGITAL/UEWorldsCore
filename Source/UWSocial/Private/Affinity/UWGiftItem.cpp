// Copyright NALWorlds Team. All Rights Reserved.

#include "Affinity/UWGiftItem.h"

#include "Affinity/UWAffinityComponent.h"
#include "Affinity/UWAffinityTags.h"
#include "Affinity/UWAffinitySubsystem.h"

int32 UUWGiftItem::GetAffinityDeltaFor(FName NPCID) const
{
	if (const int32* Found = NPCAffinityModifiers.Find(NPCID))
	{
		return *Found;
	}
	return DefaultAffinityDelta;
}

bool UUWGiftItem::ApplyTo(UUWAffinityComponent* Component, AActor* Player, FName NPCID) const
{
	if (!Component || !IsValid(Player))
	{
		return false;
	}

	const int32 Delta = GetAffinityDeltaFor(NPCID);
	if (Delta == 0)
	{
		return false;
	}

	// Build a localized history description ("Gave a rose" / "Refused the gift")
	FText Description;
	if (Delta > 0)
	{
		Description = !AcceptResponse.IsEmpty() ? AcceptResponse
			: FText::Format(NSLOCTEXT("UWGift", "GaveGift", "Gave {0}"),
				!DisplayName.IsEmpty() ? DisplayName : FText::FromName(ItemID));
	}
	else
	{
		Description = !RejectResponse.IsEmpty() ? RejectResponse
			: FText::Format(NSLOCTEXT("UWGift", "DislikedGift", "Disliked {0}"),
				!DisplayName.IsEmpty() ? DisplayName : FText::FromName(ItemID));
	}

	Component->AddAffinity(Player, Delta, UWTags::Affinity_Action_GaveGift.GetTag().GetTagName(), Description);
	return true;
}

bool UUWGiftItem::GiveTo(AActor* NPC, AActor* Player) const
{
	UUWAffinityComponent* Component = UUWAffinitySubsystem::FindOrCreateFor(NPC);
	if (!Component)
	{
		return false;
	}
	return ApplyTo(Component, Player, Component->GetNPCID());
}
