// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Objects/UWBreachableWall.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"

#include "Components/DynamicMeshComponent.h"
#include "UDynamicMesh.h"
#include "GeometryScript/GeometryScriptTypes.h"
#include "GeometryScript/MeshPrimitiveFunctions.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAABBTree3.h"
#include "Math/Ray.h"          // FRay3d (global Core type; geometry headers use it unqualified)
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS

// =====================================================================================================
// BreachableWall tests
//
// The "working hole" contract, expressed as three ray-vs-geometry invariants (the user's spec):
//   1. SOLID wall blocks         — a ray through an un-breached wall HITS geometry.
//   2. HOLE is passable          — after Breach(), a ray through the hole centre MISSES.
//   3. Remaining wall still solid — after Breach(), a ray BESIDE the hole still HITS.
//
// We test the GEOMETRY of the UDynamicMeshComponent directly (FDynamicMeshAABBTree3 raycast) rather
// than physics collision: the cut triangles ARE the complex-as-simple collision, so verifying the
// triangles is verifying what collision is cooked from — and it is fully deterministic headless
// (no PhysX scene / async-cook timing). The wall is spawned at the origin with an identity transform,
// so component-local mesh space == world space and the world-space rays below line up with the mesh.
// =====================================================================================================

namespace
{
	// A known test wall: thin in X (depth), wide in Y, tall in Z, centred on the origin.
	//   X [-25, 25]   Y [-300, 300]   Z [-200, 200]
	constexpr float WallDepth  = 50.0f;
	constexpr float WallWidth  = 600.0f;
	constexpr float WallHeight = 400.0f;

	// Build the known box directly into the component's dynamic mesh (no SourceMesh asset / CPUAccess
	// dependency — deterministic geometry for the test).
	void BuildTestWall(AUWBreachableWall* Wall)
	{
		UDynamicMesh* Mesh = Wall->WallMesh->GetDynamicMesh();
		FGeometryScriptPrimitiveOptions Options;
		UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendBox(
			Mesh, Options, FTransform::Identity,
			WallDepth, WallWidth, WallHeight,
			/*StepsX*/ 0, /*StepsY*/ 0, /*StepsZ*/ 0,
			EGeometryScriptPrimitiveOriginMode::Center);
		Wall->WallMesh->NotifyMeshUpdated();
	}

	// True if a +X ray from (-500, Y, Z) intersects the wall's current mesh geometry.
	bool RayHitsWall(AUWBreachableWall* Wall, float Y, float Z)
	{
		bool bHit = false;
		Wall->WallMesh->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Mesh)
		{
			UE::Geometry::FDynamicMeshAABBTree3 Tree(&Mesh, /*bAutoBuild*/ true);
			const FRay3d Ray(
				FVector3d(-500.0, Y, Z),
				FVector3d(1.0, 0.0, 0.0),
				/*bDirectionIsNormalized*/ true);
			const int32 HitTID = Tree.FindNearestHitTriangle(Ray);
			bHit = (HitTID >= 0); // valid triangle ids are non-negative; a miss returns InvalidID (< 0)
		});
		return bHit;
	}
}

// -----------------------------------------------------------------------------------------------------
// Sanity: class exists and participates in the damage pipeline.
// -----------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBreachableWallClassExists,
	"UEWorlds.Objects.BreachableWall.ClassExists",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBreachableWallClassExists::RunTest(const FString& Parameters)
{
	UClass* WallClass = AUWBreachableWall::StaticClass();
	TestNotNull(TEXT("BreachableWall class exists"), WallClass);
	TestTrue(TEXT("Inherits AUWPrimitive"), WallClass->IsChildOf(AUWPrimitive::StaticClass()));
	TestTrue(TEXT("Implements IUWDamageable"),
		WallClass->ImplementsInterface(UUWDamageable::StaticClass()));
	return true;
}

// -----------------------------------------------------------------------------------------------------
// THE core test: solid blocks -> hole passes -> wall beside hole still blocks.
// -----------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBreachableWallHoleIsPassable,
	"UEWorlds.Objects.BreachableWall.HoleIsPassable",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBreachableWallHoleIsPassable::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world created"), World))
	{
		return false;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AUWBreachableWall* Wall = World->SpawnActor<AUWBreachableWall>(
		AUWBreachableWall::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);

	if (!TestNotNull(TEXT("Wall spawned"), Wall))
	{
		World->DestroyWorld(false);
		return false;
	}

	BuildTestWall(Wall);

	// Ray sampling positions (Y, Z):
	//   centre   (0,  -50) -> through where the hole will be
	//   side     (200,-50) -> beside the hole, in the remaining wall (wall Y spans [-300,300])
	//   above    (0,  150) -> above the hole top, in the intact upper wall
	const float SideY = 200.0f;
	const float MidZ  = -50.0f;
	const float AboveZ = 150.0f;

	// (1) SOLID wall blocks everywhere before any breach.
	TestTrue(TEXT("Solid wall blocks the centre"), RayHitsWall(Wall, 0.0f, MidZ));
	TestTrue(TEXT("Solid wall blocks the side"),   RayHitsWall(Wall, SideY, MidZ));

	// Punch a hole at the wall centre. Normal points out of the -X face (toward a shooter on -X).
	// Radius 80 -> hole width Y in [-80, 80]; the cutter reaches down to the wall's bottom (no floor
	// actor in the test world -> Breach falls back to the bounds-bottom), giving a walkable opening.
	Wall->Breach(/*ImpactPointWorld*/ FVector(0.0f, 0.0f, 0.0f),
				 /*ImpactNormalWorld*/ FVector(-1.0f, 0.0f, 0.0f),
				 /*Radius*/ 80.0f);

	// (2) HOLE is passable — the centre ray now passes clean through.
	TestFalse(TEXT("Hole lets a ray through the centre"), RayHitsWall(Wall, 0.0f, MidZ));

	// (3) Remaining wall keeps its collision — beside and above the hole still block.
	TestTrue(TEXT("Wall beside the hole still blocks"), RayHitsWall(Wall, SideY, MidZ));
	TestTrue(TEXT("Wall above the hole still blocks"),  RayHitsWall(Wall, 0.0f, AboveZ));

	World->DestroyWorld(false);
	return true;
}

// -----------------------------------------------------------------------------------------------------
// Damage radius -> hole geometry: a bigger hit cuts a wider hole, and the cut respects the radius.
// Drives the same Multicast_Breach path the server fans out, with the radius ApplyDamage derives from
// BaseDamage. (ApplyDamage's HasAuthority gate — "only the server breaches" — is a networked concern
// verified in PIE, not in this bare-world unit; here we verify the damage->radius->geometry math.)
// -----------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBreachableWallDamageRadiusBreaches,
	"UEWorlds.Objects.BreachableWall.DamageRadiusBreaches",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBreachableWallDamageRadiusBreaches::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world created"), World))
	{
		return false;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AUWBreachableWall* Wall = World->SpawnActor<AUWBreachableWall>(
		AUWBreachableWall::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);

	if (!TestNotNull(TEXT("Wall spawned"), Wall))
	{
		World->DestroyWorld(false);
		return false;
	}

	BuildTestWall(Wall);
	TestTrue(TEXT("Wall solid before damage"), RayHitsWall(Wall, 0.0f, -50.0f));

	// Radius ApplyDamage would derive for a 200-damage hit:
	//   200 * DamageToRadiusScale(0.5) = 100, clamped to [MinBreachRadius, MaxBreachRadius] -> 100.
	// Hole spans Y in [-100, 100]. Drive the breach the way the server's multicast does.
	const float Radius = FMath::Clamp(
		200.0f * Wall->DamageToRadiusScale, Wall->MinBreachRadius, Wall->MaxBreachRadius);
	TestEqual(TEXT("Derived breach radius for 200 damage"), Radius, 100.0f);

	Wall->Multicast_Breach_Implementation(
		FVector::ZeroVector, FVector(-1.0f, 0.0f, 0.0f), Radius);

	// Inside the 100-radius hole -> passable; a wider hit than the 80-radius test reaches Y=80 too.
	TestFalse(TEXT("Centre passable after breach"), RayHitsWall(Wall, 0.0f, -50.0f));
	TestFalse(TEXT("Y=80 passable (inside the wider 100 radius)"), RayHitsWall(Wall, 80.0f, -50.0f));
	// Outside the radius -> the wall still blocks.
	TestTrue(TEXT("Y=150 still blocks (outside the blast radius)"), RayHitsWall(Wall, 150.0f, -50.0f));

	World->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
