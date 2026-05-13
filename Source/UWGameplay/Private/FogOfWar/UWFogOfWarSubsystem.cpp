// Copyright NALWorlds Team. All Rights Reserved.

#include "FogOfWar/UWFogOfWarSubsystem.h"
#include "UWGameplay.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "PixelFormat.h"
#include "TextureResource.h"
#include "RenderingThread.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/Actor.h"

static TAutoConsoleVariable<int32> CVarFogOfWarDebug(
	TEXT("uw.FogOfWar.Debug"),
	0,
	TEXT("Fog of War debug visualization. 0=off, 1=draw revealer radii, 2=also draw visible cells."),
	ECVF_Cheat);

UUWFogOfWarSubsystem::UUWFogOfWarSubsystem()
{
}

// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UUWFogOfWarSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	RecomputeGridDimensions();
	UE_LOG(LogUWGameplay, Log, TEXT("UWFogOfWarSubsystem initialized (%dx%d cells, CellSize=%.0f)"),
		WidthCells, HeightCells, CellSize);
}

void UUWFogOfWarSubsystem::Deinitialize()
{
	VisibilityMaps.Empty();
	VisibilityTextures.Empty();
	DirtyTextureTeams.Empty();
	Revealers.Empty();
	CoverageScratch.Empty();
	UE_LOG(LogUWGameplay, Log, TEXT("UWFogOfWarSubsystem deinitialized"));
	Super::Deinitialize();
}

void UUWFogOfWarSubsystem::Tick(float DeltaTime)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Drop stale revealers (their actors were destroyed).
	for (int32 i = Revealers.Num() - 1; i >= 0; --i)
	{
		if (!Revealers[i].Data.IsValid())
		{
			Revealers.RemoveAtSwap(i);
		}
	}

	TimeSinceLastUpdate += DeltaTime;
	if (TimeSinceLastUpdate >= UpdateInterval)
	{
		TickFog(TimeSinceLastUpdate);
		TimeSinceLastUpdate = 0.0f;
	}

	RefreshDirtyTextures();

#if !UE_BUILD_SHIPPING
	const int32 DebugMode = CVarFogOfWarDebug.GetValueOnAnyThread();
	if (DebugMode > 0)
	{
		for (const FRegisteredRevealer& R : Revealers)
		{
			if (AActor* A = R.Data.RevealerActor.Get())
			{
				DrawDebugCircle(World, A->GetActorLocation(), R.Data.Radius, 32,
					FColor::Yellow, false, UpdateInterval, 0, 2.0f,
					FVector(1, 0, 0), FVector(0, 1, 0), false);
			}
		}
	}
#endif
}

TStatId UUWFogOfWarSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWFogOfWarSubsystem, STATGROUP_Tickables);
}

bool UUWFogOfWarSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

UUWFogOfWarSubsystem* UUWFogOfWarSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	const UWorld* World = WorldContext->GetWorld();
	return World ? World->GetSubsystem<UUWFogOfWarSubsystem>() : nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// Configuration
// ─────────────────────────────────────────────────────────────────────────────

void UUWFogOfWarSubsystem::ConfigureGrid(FVector2D InWorldSize, FVector2D InWorldOrigin, float InCellSize)
{
	WorldSize = InWorldSize;
	WorldOrigin = InWorldOrigin;
	CellSize = FMath::Max(16.0f, InCellSize);
	RecomputeGridDimensions();

	// Reset existing state — old maps don't match new dimensions.
	VisibilityMaps.Empty();
	VisibilityTextures.Empty();
	DirtyTextureTeams.Empty();

	UE_LOG(LogUWGameplay, Log, TEXT("FogOfWar grid reconfigured: %dx%d cells"), WidthCells, HeightCells);
}

void UUWFogOfWarSubsystem::RecomputeGridDimensions()
{
	WidthCells  = FMath::Max(1, FMath::CeilToInt(WorldSize.X / CellSize));
	HeightCells = FMath::Max(1, FMath::CeilToInt(WorldSize.Y / CellSize));
	CoverageScratch.SetNumZeroed(WidthCells * HeightCells);
}

// ─────────────────────────────────────────────────────────────────────────────
// Revealer API
// ─────────────────────────────────────────────────────────────────────────────

int32 UUWFogOfWarSubsystem::RegisterRevealer(const FUWFogRevealer& Revealer)
{
	if (!Revealer.IsValid() || Revealer.Radius <= 0.0f)
	{
		return 0;
	}

	FRegisteredRevealer Entry;
	Entry.Handle = NextRevealerHandle++;
	Entry.Data = Revealer;
	Revealers.Add(MoveTemp(Entry));

	// Make sure a map exists for the team.
	GetOrCreateMap(Revealer.TeamID);
	return Revealers.Last().Handle;
}

void UUWFogOfWarSubsystem::UnregisterRevealer(AActor* RevealerActor)
{
	if (!RevealerActor)
	{
		return;
	}
	for (int32 i = Revealers.Num() - 1; i >= 0; --i)
	{
		if (Revealers[i].Data.RevealerActor.Get() == RevealerActor)
		{
			Revealers.RemoveAtSwap(i);
		}
	}
}

void UUWFogOfWarSubsystem::UnregisterRevealerByHandle(int32 Handle)
{
	for (int32 i = 0; i < Revealers.Num(); ++i)
	{
		if (Revealers[i].Handle == Handle)
		{
			Revealers.RemoveAtSwap(i);
			return;
		}
	}
}

bool UUWFogOfWarSubsystem::UpdateRevealer(int32 Handle, float NewRadius, int32 NewTeamID)
{
	for (FRegisteredRevealer& R : Revealers)
	{
		if (R.Handle == Handle)
		{
			R.Data.Radius = FMath::Max(0.0f, NewRadius);
			R.Data.TeamID = NewTeamID;
			GetOrCreateMap(NewTeamID);
			return true;
		}
	}
	return false;
}

// ─────────────────────────────────────────────────────────────────────────────
// Queries
// ─────────────────────────────────────────────────────────────────────────────

bool UUWFogOfWarSubsystem::WorldToCell(FVector WorldPos, FIntPoint& OutCell) const
{
	if (CellSize <= 0.0f || WidthCells <= 0 || HeightCells <= 0)
	{
		return false;
	}
	const float LocalX = static_cast<float>(WorldPos.X) - static_cast<float>(WorldOrigin.X);
	const float LocalY = static_cast<float>(WorldPos.Y) - static_cast<float>(WorldOrigin.Y);
	const int32 CX = FMath::FloorToInt(LocalX / CellSize);
	const int32 CY = FMath::FloorToInt(LocalY / CellSize);
	if (CX < 0 || CY < 0 || CX >= WidthCells || CY >= HeightCells)
	{
		return false;
	}
	OutCell = FIntPoint(CX, CY);
	return true;
}

FVector UUWFogOfWarSubsystem::CellToWorld(FIntPoint Cell) const
{
	const double CenterX = static_cast<double>(WorldOrigin.X) + (static_cast<double>(Cell.X) + 0.5) * CellSize;
	const double CenterY = static_cast<double>(WorldOrigin.Y) + (static_cast<double>(Cell.Y) + 0.5) * CellSize;
	return FVector(CenterX, CenterY, 0.0);
}

EUWFogVisibility UUWFogOfWarSubsystem::GetVisibilityAt(FVector WorldPos, int32 TeamID) const
{
	FIntPoint Cell;
	if (!WorldToCell(WorldPos, Cell))
	{
		return EUWFogVisibility::Unexplored;
	}
	const TArray<uint8>* Map = VisibilityMaps.Find(TeamID);
	if (!Map || Map->Num() != WidthCells * HeightCells)
	{
		return EUWFogVisibility::Unexplored;
	}
	const uint8 V = (*Map)[CellIndex(Cell.X, Cell.Y)];
	return static_cast<EUWFogVisibility>(V);
}

bool UUWFogOfWarSubsystem::IsVisible(FVector WorldPos, int32 TeamID) const
{
	return GetVisibilityAt(WorldPos, TeamID) == EUWFogVisibility::Visible;
}

bool UUWFogOfWarSubsystem::IsActorVisibleToTeam(AActor* Actor, int32 TeamID) const
{
	if (!Actor)
	{
		return false;
	}
	return IsVisible(Actor->GetActorLocation(), TeamID);
}

bool UUWFogOfWarSubsystem::IsExplored(FVector WorldPos, int32 TeamID) const
{
	const EUWFogVisibility V = GetVisibilityAt(WorldPos, TeamID);
	return V == EUWFogVisibility::Explored || V == EUWFogVisibility::Visible;
}

// ─────────────────────────────────────────────────────────────────────────────
// Maintenance
// ─────────────────────────────────────────────────────────────────────────────

TArray<uint8>& UUWFogOfWarSubsystem::GetOrCreateMap(int32 TeamID)
{
	TArray<uint8>* Existing = VisibilityMaps.Find(TeamID);
	if (Existing && Existing->Num() == WidthCells * HeightCells)
	{
		return *Existing;
	}
	TArray<uint8>& Map = VisibilityMaps.FindOrAdd(TeamID);
	Map.Reset();
	Map.SetNumZeroed(WidthCells * HeightCells);
	return Map;
}

void UUWFogOfWarSubsystem::ClearTeamVisibility(int32 TeamID)
{
	TArray<uint8>& Map = GetOrCreateMap(TeamID);
	FMemory::Memzero(Map.GetData(), Map.Num());
	DirtyTextureTeams.Add(TeamID);
}

void UUWFogOfWarSubsystem::RevealAll(int32 TeamID)
{
	TArray<uint8>& Map = GetOrCreateMap(TeamID);
	for (uint8& Cell : Map)
	{
		Cell = static_cast<uint8>(EUWFogVisibility::Visible);
	}
	DirtyTextureTeams.Add(TeamID);
}

// ─────────────────────────────────────────────────────────────────────────────
// Fog Tick
// ─────────────────────────────────────────────────────────────────────────────

void UUWFogOfWarSubsystem::TickFog(float /*DeltaTime*/)
{
	if (WidthCells <= 0 || HeightCells <= 0)
	{
		return;
	}

	// Collect set of teams in play (from maps + revealers).
	TSet<int32> TeamsInPlay;
	for (auto& Pair : VisibilityMaps) { TeamsInPlay.Add(Pair.Key); }
	for (const FRegisteredRevealer& R : Revealers) { TeamsInPlay.Add(R.Data.TeamID); }

	for (int32 TeamID : TeamsInPlay)
	{
		TArray<uint8>& Map = GetOrCreateMap(TeamID);
		TickFogForTeam(TeamID, Map);
	}
}

void UUWFogOfWarSubsystem::TickFogForTeam(int32 TeamID, TArray<uint8>& Map)
{
	const int32 NumCells = WidthCells * HeightCells;
	if (Map.Num() != NumCells)
	{
		return;
	}

	// Reset coverage scratch (0 = no revealer touched this cell this frame).
	if (CoverageScratch.Num() != NumCells)
	{
		CoverageScratch.SetNumZeroed(NumCells);
	}
	else
	{
		FMemory::Memzero(CoverageScratch.GetData(), CoverageScratch.Num());
	}

	bool bAnyChange = false;

	// Step 1: stamp Visible from each revealer for this team.
	for (const FRegisteredRevealer& Entry : Revealers)
	{
		const FUWFogRevealer& Rev = Entry.Data;
		if (Rev.TeamID != TeamID || !Rev.IsValid() || Rev.Radius <= 0.0f)
		{
			continue;
		}
		ApplyRevealer(Rev, Map);
	}

	// Step 2: downgrade previously-Visible cells that no revealer covered this frame.
	if (bAllowVisibleToExploredDowngrade)
	{
		for (int32 i = 0; i < NumCells; ++i)
		{
			const uint8 OldV = Map[i];
			if (OldV == static_cast<uint8>(EUWFogVisibility::Visible) && CoverageScratch[i] == 0)
			{
				Map[i] = static_cast<uint8>(EUWFogVisibility::Explored);
				bAnyChange = true;

				if (OnVisibilityChanged.IsBound())
				{
					const FIntPoint Cell(i % WidthCells, i / WidthCells);
					OnVisibilityChanged.Broadcast(TeamID, Cell,
						EUWFogVisibility::Visible, EUWFogVisibility::Explored);
				}
			}
		}
	}

	if (bAnyChange)
	{
		DirtyTextureTeams.Add(TeamID);
	}
}

void UUWFogOfWarSubsystem::ApplyRevealer(const FUWFogRevealer& Rev, TArray<uint8>& Map)
{
	const AActor* A = Rev.RevealerActor.Get();
	if (!A)
	{
		return;
	}

	const FVector Pos = A->GetActorLocation();
	const float CenterLocalX = static_cast<float>(Pos.X - WorldOrigin.X);
	const float CenterLocalY = static_cast<float>(Pos.Y - WorldOrigin.Y);

	const int32 CenterCellX = FMath::FloorToInt(CenterLocalX / CellSize);
	const int32 CenterCellY = FMath::FloorToInt(CenterLocalY / CellSize);
	const int32 CellRadius  = FMath::CeilToInt(Rev.Radius / CellSize);

	const int32 MinX = FMath::Max(0, CenterCellX - CellRadius);
	const int32 MaxX = FMath::Min(WidthCells - 1, CenterCellX + CellRadius);
	const int32 MinY = FMath::Max(0, CenterCellY - CellRadius);
	const int32 MaxY = FMath::Min(HeightCells - 1, CenterCellY + CellRadius);

	const float RadiusSq = Rev.Radius * Rev.Radius;

	const uint8 VisibleV  = static_cast<uint8>(EUWFogVisibility::Visible);
	const uint8 ExploredV = static_cast<uint8>(EUWFogVisibility::Explored);

	for (int32 CY = MinY; CY <= MaxY; ++CY)
	{
		for (int32 CX = MinX; CX <= MaxX; ++CX)
		{
			const float CenterX = (CX + 0.5f) * CellSize;
			const float CenterY = (CY + 0.5f) * CellSize;
			const float DX = CenterX - CenterLocalX;
			const float DY = CenterY - CenterLocalY;
			if (DX * DX + DY * DY > RadiusSq)
			{
				continue;
			}

			const int32 Idx = CellIndex(CX, CY);
			CoverageScratch[Idx] = 1;

			const uint8 OldV = Map[Idx];
			uint8 NewV = OldV;

			if (Rev.bRevealsTerrain)
			{
				NewV = VisibleV;
			}
			else if (OldV < ExploredV)
			{
				// Non-terrain revealer: doesn't permanently explore unseen ground.
				NewV = VisibleV;
			}

			if (Rev.bRevealsForever)
			{
				// At minimum mark Explored permanently.
				if (OldV < ExploredV)
				{
					Map[Idx] = ExploredV;
				}
			}

			if (NewV != OldV)
			{
				Map[Idx] = NewV;
				if (OnVisibilityChanged.IsBound())
				{
					OnVisibilityChanged.Broadcast(Rev.TeamID, FIntPoint(CX, CY),
						static_cast<EUWFogVisibility>(OldV),
						static_cast<EUWFogVisibility>(NewV));
				}
				DirtyTextureTeams.Add(Rev.TeamID);
			}
		}
	}
}

// ─────────────────────────────────────────────────────────────────────────────
// Texture output
// ─────────────────────────────────────────────────────────────────────────────

UTexture2D* UUWFogOfWarSubsystem::GetVisibilityTexture(int32 TeamID)
{
	if (WidthCells <= 0 || HeightCells <= 0)
	{
		return nullptr;
	}

	TObjectPtr<UTexture2D>* Existing = VisibilityTextures.Find(TeamID);
	if (Existing && IsValid(*Existing) &&
		(*Existing)->GetSizeX() == WidthCells && (*Existing)->GetSizeY() == HeightCells)
	{
		// Make sure data is up to date.
		DirtyTextureTeams.Add(TeamID);
		RefreshDirtyTextures();
		return *Existing;
	}

	UTexture2D* NewTex = UTexture2D::CreateTransient(WidthCells, HeightCells, PF_G8,
		*FString::Printf(TEXT("FogVisibility_Team%d"), TeamID));
	if (!NewTex)
	{
		return nullptr;
	}
	NewTex->Filter = TF_Bilinear;
	NewTex->SRGB = false;
	NewTex->NeverStream = true;
	// UPROPERTY TMap keeps the texture rooted; no AddToRoot needed.

	VisibilityTextures.Add(TeamID, NewTex);
	DirtyTextureTeams.Add(TeamID);
	RefreshDirtyTextures();
	return NewTex;
}

void UUWFogOfWarSubsystem::RefreshDirtyTextures()
{
	if (DirtyTextureTeams.Num() == 0)
	{
		return;
	}

	for (int32 TeamID : DirtyTextureTeams)
	{
		TObjectPtr<UTexture2D>* TexPtr = VisibilityTextures.Find(TeamID);
		if (!TexPtr || !IsValid(*TexPtr))
		{
			continue;
		}
		UTexture2D* Tex = *TexPtr;
		const TArray<uint8>* Map = VisibilityMaps.Find(TeamID);
		if (!Map || Map->Num() != WidthCells * HeightCells)
		{
			continue;
		}
		if (Tex->GetSizeX() != WidthCells || Tex->GetSizeY() != HeightCells)
		{
			continue;
		}

		FTexture2DMipMap& Mip = Tex->GetPlatformData()->Mips[0];
		uint8* Dest = static_cast<uint8*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
		if (Dest)
		{
			const int32 NumCells = Map->Num();
			for (int32 i = 0; i < NumCells; ++i)
			{
				switch (static_cast<EUWFogVisibility>((*Map)[i]))
				{
				case EUWFogVisibility::Visible:    Dest[i] = 255; break;
				case EUWFogVisibility::Explored:   Dest[i] = 128; break;
				case EUWFogVisibility::Unexplored: default: Dest[i] = 0; break;
				}
			}
			Mip.BulkData.Unlock();
			Tex->UpdateResource();
		}
	}
	DirtyTextureTeams.Reset();
}
