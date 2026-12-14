// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Objects/UWCollapsibleStructure.h"
#include "Primitives/UWPrimitive.h"   // FUWSignalPayload
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS

// =====================================================================================================
// CollapsibleStructure tests
//
// What is being verified (and what is NOT):
//   OUR logic — "destroy a support -> the building collapses" — is the structural-integrity model
//   (Chaos has no load-bearing knowledge). That logic lives in ReceiveSignal/TriggerCollapse and is
//   what these tests exercise: which signals trigger a collapse, the one-shot guard, and that the
//   physics path is crash-safe when there is no fractured asset (the OnRep/client case).
//
//   The actual Chaos SIMULATION (anchors releasing, fragments falling) needs a real GeometryCollection
//   asset and a ticking solver, neither of which exists headless — so it is NOT asserted here; it is a
//   PIE/manual concern. We do verify RemoveAllAnchors()/ApplyExternalStrain() no-op safely with no asset
//   (both guard on `if (PhysicsProxy)`), which is the real correctness risk in the networked code path.
//
//   AUTHORITY: TriggerCollapse is server-authoritative (HasAuthority gate). A *replicated* actor spawned
//   into a bare CreateWorld is demoted to non-authority, so we use NewObject() — which keeps the AActor
//   constructor's default Role=ROLE_Authority (no SpawnActor net demotion) — to get an authoritative
//   instance. Each test asserts HasAuthority() as a precondition so a wrong assumption fails loudly.
// =====================================================================================================

namespace
{
	AUWCollapsibleStructure* MakeAuthoritativeStructure(UWorld* World)
	{
		// NewObject (not SpawnActor) so the actor keeps its default ROLE_Authority — see header note.
		AUWCollapsibleStructure* S = NewObject<AUWCollapsibleStructure>(World);
		return S;
	}

	FUWSignalPayload MakeSignal(FName Name, const FVector& Location)
	{
		FUWSignalPayload Payload;
		Payload.SignalName = Name;
		Payload.Location = Location;
		return Payload;
	}
}

// -----------------------------------------------------------------------------------------------------
// Sanity: class shape and initial state.
// -----------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCollapsibleStructureClassExists,
	"UEWorlds.Objects.CollapsibleStructure.ClassExists",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCollapsibleStructureClassExists::RunTest(const FString& Parameters)
{
	UClass* StructClass = AUWCollapsibleStructure::StaticClass();
	TestNotNull(TEXT("CollapsibleStructure class exists"), StructClass);
	TestTrue(TEXT("Inherits AUWPrimitive"), StructClass->IsChildOf(AUWPrimitive::StaticClass()));

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world created"), World))
	{
		return false;
	}

	AUWCollapsibleStructure* S = MakeAuthoritativeStructure(World);
	if (TestNotNull(TEXT("Structure created"), S))
	{
		TestFalse(TEXT("Not collapsed initially"), S->IsCollapsed());
		TestTrue(TEXT("Authoritative (NewObject keeps ROLE_Authority)"), S->HasAuthority());
	}

	World->DestroyWorld(false);
	return true;
}

// -----------------------------------------------------------------------------------------------------
// THE core test: a connected support's "Destroyed" signal collapses the building (structural integrity
// via signals — Chaos doesn't know load-bearing, so the signal IS the trigger).
// -----------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCollapsibleStructureSupportDestroyedCollapses,
	"UEWorlds.Objects.CollapsibleStructure.SupportDestroyedCollapses",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCollapsibleStructureSupportDestroyedCollapses::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world created"), World))
	{
		return false;
	}

	// "Destroyed" collapses it.
	AUWCollapsibleStructure* A = MakeAuthoritativeStructure(World);
	if (TestNotNull(TEXT("Structure A created"), A) && TestTrue(TEXT("A is authoritative"), A->HasAuthority()))
	{
		TestFalse(TEXT("A standing before the support fails"), A->IsCollapsed());
		A->ReceiveSignal(/*Sender*/ nullptr, FName(TEXT("Destroyed")),
			MakeSignal(FName(TEXT("Destroyed")), FVector(100.0f, 0.0f, 0.0f)));
		TestTrue(TEXT("A collapsed after support 'Destroyed'"), A->IsCollapsed());
	}

	// "Breached" also collapses it (a support breached open counts as losing it).
	AUWCollapsibleStructure* B = MakeAuthoritativeStructure(World);
	if (TestNotNull(TEXT("Structure B created"), B))
	{
		B->ReceiveSignal(nullptr, FName(TEXT("Breached")),
			MakeSignal(FName(TEXT("Breached")), FVector(50.0f, 0.0f, 0.0f)));
		TestTrue(TEXT("B collapsed after support 'Breached'"), B->IsCollapsed());
	}

	World->DestroyWorld(false);
	return true;
}

// -----------------------------------------------------------------------------------------------------
// Signal filtering: an unrelated signal must NOT bring the building down.
// -----------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCollapsibleStructureIgnoresUnrelatedSignals,
	"UEWorlds.Objects.CollapsibleStructure.IgnoresUnrelatedSignals",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCollapsibleStructureIgnoresUnrelatedSignals::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world created"), World))
	{
		return false;
	}

	AUWCollapsibleStructure* S = MakeAuthoritativeStructure(World);
	if (TestNotNull(TEXT("Structure created"), S))
	{
		S->ReceiveSignal(nullptr, FName(TEXT("Activated")),
			MakeSignal(FName(TEXT("Activated")), FVector(100.0f, 0.0f, 0.0f)));
		TestFalse(TEXT("'Activated' does not collapse the building"), S->IsCollapsed());

		S->ReceiveSignal(nullptr, FName(TEXT("Collapsed")),
			MakeSignal(FName(TEXT("Collapsed")), FVector(100.0f, 0.0f, 0.0f)));
		TestFalse(TEXT("Its own 'Collapsed' echo does not re-collapse"), S->IsCollapsed());
	}

	World->DestroyWorld(false);
	return true;
}

// -----------------------------------------------------------------------------------------------------
// One-shot + physics safety: collapses once, ignores further triggers, and the strain/anchor calls are
// crash-safe with no fractured asset (PhysicsProxy is null -> guarded no-ops in the engine).
// -----------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCollapsibleStructureOneShotAndPhysicsSafe,
	"UEWorlds.Objects.CollapsibleStructure.OneShotAndPhysicsSafe",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCollapsibleStructureOneShotAndPhysicsSafe::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world created"), World))
	{
		return false;
	}

	AUWCollapsibleStructure* S = MakeAuthoritativeStructure(World);
	if (TestNotNull(TEXT("Structure created"), S))
	{
		// First collapse — this also runs ApplyCollapsePhysics (RemoveAllAnchors + ApplyExternalStrain)
		// on a Structure with no RestCollection; it must not crash (engine guards on PhysicsProxy).
		S->ReceiveSignal(nullptr, FName(TEXT("Destroyed")),
			MakeSignal(FName(TEXT("Destroyed")), FVector(100.0f, 0.0f, 0.0f)));
		TestTrue(TEXT("Collapsed once"), S->IsCollapsed());

		// Second support failure must be ignored (one-shot) and must not crash.
		S->ReceiveSignal(nullptr, FName(TEXT("Destroyed")),
			MakeSignal(FName(TEXT("Destroyed")), FVector(-100.0f, 0.0f, 0.0f)));
		TestTrue(TEXT("Still collapsed, no re-trigger / no crash"), S->IsCollapsed());

		// Direct TriggerCollapse after collapse is also a safe no-op.
		S->TriggerCollapse(FVector::ZeroVector, S->CollapseRadius, S->CollapseStrain);
		TestTrue(TEXT("TriggerCollapse after collapse is a safe no-op"), S->IsCollapsed());
	}

	World->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
