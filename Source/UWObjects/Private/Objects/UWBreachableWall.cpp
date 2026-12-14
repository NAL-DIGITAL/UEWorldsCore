// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWBreachableWall.h"
#include "Components/DynamicMeshComponent.h"
#include "UDynamicMesh.h"
#include "GeometryScript/GeometryScriptTypes.h"
#include "GeometryScript/MeshAssetFunctions.h"
#include "GeometryScript/MeshPrimitiveFunctions.h"
#include "GeometryScript/MeshBooleanFunctions.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "NavigationSystem.h"
#include "AI/NavigationSystemBase.h"
#include "UWObjects.h"

AUWBreachableWall::AUWBreachableWall()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	WallMesh = CreateDefaultSubobject<UDynamicMeshComponent>(TEXT("WallMesh"));
	RootComponent = WallMesh;
	WallMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	WallMesh->SetCollisionObjectType(ECC_WorldStatic);

	// Cook collision off the game thread so cutting a hole doesn't hitch the frame.
	WallMesh->bUseAsyncCooking = true;
}

void AUWBreachableWall::BeginPlay()
{
	Super::BeginPlay();

	// Build geometry on EVERY machine (server + clients) so the wall — and any later breaches —
	// exist locally everywhere. Geometry is never replicated; only the breach cause is.
	RebuildFromSource();
}

void AUWBreachableWall::RebuildFromSource()
{
	if (!WallMesh)
	{
		return;
	}

	UDynamicMesh* TargetMesh = WallMesh->GetDynamicMesh();
	if (!TargetMesh)
	{
		return;
	}

	if (SourceMesh)
	{
		FGeometryScriptCopyMeshFromAssetOptions AssetOptions;
		FGeometryScriptMeshReadLOD RequestedLOD;
		// SourceModel LODs are not available at runtime — use RenderData (needs Allow CPUAccess at cook).
		RequestedLOD.LODType = EGeometryScriptLODType::RenderData;
		RequestedLOD.LODIndex = 0;

		EGeometryScriptOutcomePins Outcome = EGeometryScriptOutcomePins::Failure;
		UGeometryScriptLibrary_StaticMeshFunctions::CopyMeshFromStaticMesh(
			SourceMesh, TargetMesh, AssetOptions, RequestedLOD, Outcome);

		if (Outcome != EGeometryScriptOutcomePins::Success)
		{
			UE_LOG(LogUWObjects, Warning,
				TEXT("BreachableWall %s: failed to copy SourceMesh '%s' (RenderData LOD unavailable? enable Allow CPUAccess)."),
				*GetName(), *SourceMesh->GetName());
		}

		// Mirror the static mesh materials onto the dynamic component (section i -> material slot i).
		const TArray<FStaticMaterial>& StaticMats = SourceMesh->GetStaticMaterials();
		if (StaticMats.Num() > 0)
		{
			TArray<UMaterialInterface*> Materials;
			Materials.Reserve(StaticMats.Num());
			for (const FStaticMaterial& Mat : StaticMats)
			{
				Materials.Add(Mat.MaterialInterface);
			}
			WallMesh->ConfigureMaterialSet(Materials);
		}
	}

	// Use the cut triangles themselves as collision so the hole is physically walkable/shootable.
	WallMesh->bEnableComplexCollision = true;
	WallMesh->SetComplexAsSimpleCollisionEnabled(true, /*bImmediateUpdate*/ false);

	WallMesh->NotifyMeshUpdated();
	WallMesh->UpdateCollision(/*bOnlyIfPending*/ false);
}

void AUWBreachableWall::Breach(const FVector& ImpactPointWorld, const FVector& ImpactNormalWorld, float Radius)
{
	if (!WallMesh)
	{
		return;
	}

	UDynamicMesh* TargetMesh = WallMesh->GetDynamicMesh();
	UWorld* World = GetWorld();
	if (!TargetMesh || !World)
	{
		return;
	}

	Radius = FMath::Max(Radius, 1.0f);

	// ---------------------------------------------------------------------------------------------
	// WALKABLE, NOT A WINDOW: find the floor so the cutter reaches the ground.
	// Trace straight DOWN from just above the impact; the bottom of the hole snaps to whatever floor
	// we hit. If nothing is hit, fall back to the wall's own bounds-bottom so we never cut a window.
	// ---------------------------------------------------------------------------------------------
	const FVector TraceStart = ImpactPointWorld + FVector(0.0f, 0.0f, Radius);
	const FVector TraceEnd = TraceStart - FVector(0.0f, 0.0f, 100000.0f);

	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(UWBreachFloorTrace), /*bTraceComplex*/ false, this);
	TraceParams.AddIgnoredActor(this); // don't let the wall's own collision count as the floor

	float FloorZ;
	FHitResult FloorHit;
	if (World->LineTraceSingleByChannel(FloorHit, TraceStart, TraceEnd, ECC_WorldStatic, TraceParams))
	{
		FloorZ = FloorHit.ImpactPoint.Z;
	}
	else
	{
		FloorZ = GetComponentsBoundingBox(/*bNonColliding*/ true).Min.Z;
	}

	// Cut from a bit above the impact down to the floor.
	const float TopZ = ImpactPointWorld.Z + Radius;
	const float Height = FMath::Max(TopZ - FloorZ, Radius); // at least window-sized as a safety floor

	// ---------------------------------------------------------------------------------------------
	// Build the cutter box transform in WORLD space.
	// Local X (depth) is aligned to the (flattened) wall normal so the box punches straight through
	// the wall thickness; local Y is the hole width along the wall; local Z spans impact..floor.
	// ---------------------------------------------------------------------------------------------
	FVector FlatPunch = FVector(ImpactNormalWorld.X, ImpactNormalWorld.Y, 0.0f).GetSafeNormal();
	if (FlatPunch.IsNearlyZero())
	{
		FlatPunch = GetActorForwardVector();
	}

	const FVector BoxCenter(ImpactPointWorld.X, ImpactPointWorld.Y, (TopZ + FloorZ) * 0.5f);
	const FRotator BoxRot = FRotationMatrix::MakeFromXZ(FlatPunch, FVector::UpVector).Rotator();
	const FTransform CutterWorld(BoxRot, BoxCenter);

	// Build the cutting tool as a transient box (centered on its transform).
	UDynamicMesh* ToolMesh = NewObject<UDynamicMesh>(this);
	if (!ToolMesh)
	{
		return;
	}

	FGeometryScriptPrimitiveOptions PrimitiveOptions;
	UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendBox(
		ToolMesh,
		PrimitiveOptions,
		FTransform::Identity,
		/*DimensionX (depth, through wall)*/ WallPunchDepth,
		/*DimensionY (width along wall)   */ Radius * 2.0f,
		/*DimensionZ (impact..floor)      */ Height,
		/*StepsX*/ 0, /*StepsY*/ 0, /*StepsZ*/ 0,
		EGeometryScriptPrimitiveOriginMode::Center);

	// Subtract the tool from the wall. The wall mesh lives in component-local space, the tool in
	// world space — pass each its own transform and request the result back in target (local) space.
	FGeometryScriptMeshBooleanOptions BooleanOptions;
	BooleanOptions.bFillHoles = true;
	BooleanOptions.bSimplifyOutput = true;
	BooleanOptions.OutputTransformSpace = EGeometryScriptBooleanOutputSpace::TargetTransformSpace;

	UGeometryScriptLibrary_MeshBooleanFunctions::ApplyMeshBoolean(
		TargetMesh,
		WallMesh->GetComponentTransform(),
		ToolMesh,
		CutterWorld,
		EGeometryScriptBooleanOperation::Subtract,
		BooleanOptions);

	// (1) RENDER + (2) COLLISION — rebuild the render proxy and re-cook the (complex) collision async.
	WallMesh->NotifyMeshUpdated();
	WallMesh->UpdateCollision(/*bOnlyIfPending*/ true);

	// (3) NAVMESH — ask the nav system to re-generate nav data over this wall so AI can path through.
	// Only takes effect if the wall's nav data RuntimeGeneration == Dynamic AND the level uses
	// Navigation Invokers (or a runtime-generated nav volume) — a Project Settings > Navigation dependency.
	if (UNavigationSystemV1::GetCurrent(World))
	{
		FNavigationSystem::UpdateComponentData(*WallMesh);
	}

	// Notify connected primitives (e.g. open a gate / trigger an alarm when the wall is breached).
	FUWSignalPayload Payload;
	Payload.SignalName = TEXT("Breached");
	Payload.Value = Radius;
	Payload.Location = ImpactPointWorld;
	SendSignal(TEXT("Breached"), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("BreachableWall %s: breached r=%.1f at %s (floorZ=%.1f, height=%.1f)"),
		*GetName(), Radius, *ImpactPointWorld.ToString(), FloorZ, Height);
}

void AUWBreachableWall::Multicast_Breach_Implementation(FVector ImpactPoint, FVector ImpactNormal, float Radius)
{
	// Runs on the server (multicast invoked from server) and every client — identical hole everywhere.
	Breach(ImpactPoint, ImpactNormal, Radius);
}

float AUWBreachableWall::ApplyDamage_Implementation(const FUWDamageContext& Context)
{
	// Server is authoritative over whether a breach occurs and how big it is.
	if (!HasAuthority())
	{
		return 0.0f;
	}

	const float Radius = FMath::Clamp(Context.BaseDamage * DamageToRadiusScale, MinBreachRadius, MaxBreachRadius);

	// Fan the cause out; every machine reproduces the identical hole locally (incl. the server itself).
	Multicast_Breach(Context.HitLocation, Context.HitNormal, Radius);

	return Context.BaseDamage;
}
