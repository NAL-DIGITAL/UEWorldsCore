// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UWNPCTypes.h"
#include "UWNPCGroupSubsystem.generated.h"

/**
 * UWNPCGroupSubsystem — manages NPC group coordination.
 *
 * Two coordination models:
 * - Peer: equals using Boids emergent behavior (bird flocks, zombie hordes)
 * - Leader: top-down coordination with role assignment (wolf packs, guard squads)
 *
 * NPCs with matching GroupTags can form groups together.
 * Server-authoritative — all group state is managed on the server.
 */
UCLASS()
class UWAI_API UUWNPCGroupSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** Create a new group. Returns handle. */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Group")
	FUWGroupHandle CreateGroup(const FUWNPCHandle& LeaderHandle, EUWGroupStrategy Strategy,
	                           const FGameplayTagContainer& GroupTags, EUWFormationType Formation);

	UFUNCTION(BlueprintCallable, Category = "UW|AI|Group")
	bool JoinGroup(const FUWNPCHandle& NPCHandle, const FUWGroupHandle& GroupHandle);

	UFUNCTION(BlueprintCallable, Category = "UW|AI|Group")
	void LeaveGroup(const FUWNPCHandle& NPCHandle);

	UFUNCTION(BlueprintCallable, Category = "UW|AI|Group")
	void DisbandGroup(const FUWGroupHandle& GroupHandle);

	/** Find groups with matching tags within radius */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Group")
	TArray<FUWGroupHandle> FindGroupsNearby(const FVector& Location, float Radius,
	                                         const FGameplayTagContainer& RequiredTags) const;

	/** Get group data (returns nullptr if invalid handle) */
	const FUWNPCGroup* GetGroup(const FUWGroupHandle& GroupHandle) const;

	/** Get the group an NPC belongs to */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Group")
	FUWGroupHandle GetNPCGroup(const FUWNPCHandle& NPCHandle) const;

	/** Assign tactical role to group member (Leader groups only) */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Group")
	void AssignRole(const FUWNPCHandle& NPCHandle, EUWTacticalRole Role);

	UFUNCTION(BlueprintPure, Category = "UW|AI|Group")
	EUWTacticalRole GetAssignedRole(const FUWNPCHandle& NPCHandle) const;

	/** Update group state (leader decides transitions) */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Group")
	void SetGroupState(const FUWGroupHandle& GroupHandle, EUWGroupState NewState);

	/** Report threat to shared threat board */
	void ReportThreat(const FUWGroupHandle& GroupHandle, const FUWNPCHandle& ThreatHandle, const FVector& Location);

	/** Get NPC's world location (from registered actor) */
	FVector GetNPCLocation(const FUWNPCHandle& NPCHandle) const;

	/** Register/unregister NPC handle → actor mapping for location queries */
	void RegisterNPCActor(const FUWNPCHandle& NPCHandle, AActor* Actor);
	void UnregisterNPCActor(const FUWNPCHandle& NPCHandle);

	/** Calculate world-space offset for a member's formation slot */
	FVector CalculateFormationOffset(const FUWNPCGroup& Group, int32 MemberIndex) const;

private:
	void UpdateFormations(float DeltaTime);
	void CleanDeadMembers();
	void TryPromoteNewLeader(FUWNPCGroup& Group);

	int32 NextGroupID = 1;

	TMap<int32, FUWNPCGroup> Groups;

	/** NPC → Group mapping for fast lookup */
	TMap<FUWNPCHandle, FUWGroupHandle> NPCToGroup;

	/** NPC → Role mapping */
	TMap<FUWNPCHandle, EUWTacticalRole> NPCRoles;

	/** NPC → Actor mapping for location queries */
	TMap<FUWNPCHandle, TWeakObjectPtr<AActor>> NPCActors;
};
