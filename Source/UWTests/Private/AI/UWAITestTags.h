// Copyright NALWorlds Team. All Rights Reserved.
//
// Roles and ambient actions used by the SmartLocation and TupleSpace specs.
//
// ── Why these live here ──
//
// Both specs asked for "UW.AI.Role.Sitter", "UW.AI.Action.Sit" and friends through
// RequestGameplayTag(name, /*ErrorIfNotFound=*/false), and nothing had ever registered that
// branch: UWNPCTags.cpp owns UW.AI.Action.MeleeAttack ... ThrowAtTarget and no Role leaves
// at all. So every one of those calls returned an EMPTY tag, and an empty tag is the worst
// possible test fixture - it does not fail a comparison, it makes comparisons succeed.
// Two empty ActionTags are ==, so assertions about "the rule that matched" passed while
// matching nothing, and UUWAmbientRuleSet::FindMatchingRule skipped its role filter
// entirely, which is how a Talker rule came back for a Sitter participant.
//
// Declaring them in one place in the test module (UWTests is DeveloperTool, not shipped)
// gives both specs real tags without inventing production taxonomy. Docs/Taxonomy/Domains/
// AI.md already lists UW.AI.Role as a branch whose leaves nobody ever declared - whether
// they belong in UWNPCTags.h is an owner-level question, not a test's to answer.

#pragma once

#include "NativeGameplayTags.h"

UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_UWTest_Role_Sitter);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_UWTest_Role_Talker);

UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_UWTest_Action_Sit);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_UWTest_Action_StandUp);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_UWTest_Action_Dance);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_UWTest_Action_Talk);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_UWTest_Action_Leave);
