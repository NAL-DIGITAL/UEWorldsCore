// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWHoop.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "GameplayTagAssetInterface.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UWObjects.h"

AUWHoop::AUWHoop()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	HoopMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HoopMesh"));
	HoopMesh->SetupAttachment(Root);
	HoopMesh->SetCollisionProfileName(TEXT("BlockAll"));

	// Score zone: narrow box inside the hoop
	ScoreZone = CreateDefaultSubobject<UBoxComponent>(TEXT("ScoreZone"));
	ScoreZone->SetupAttachment(Root);
	ScoreZone->SetBoxExtent(FVector(22.5f, 22.5f, 10.0f));
	ScoreZone->SetRelativeLocation(FVector(0.0f, 0.0f, Height));
	ScoreZone->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	ScoreZone->SetGenerateOverlapEvents(true);

	// Rim detector: slightly larger ring around the rim
	RimDetector = CreateDefaultSubobject<UBoxComponent>(TEXT("RimDetector"));
	RimDetector->SetupAttachment(Root);
	RimDetector->SetBoxExtent(FVector(30.0f, 30.0f, 5.0f));
	RimDetector->SetRelativeLocation(FVector(0.0f, 0.0f, Height + 5.0f));
	RimDetector->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	RimDetector->SetGenerateOverlapEvents(true);
}

void AUWHoop::BeginPlay()
{
	Super::BeginPlay();

	// Update component positions based on settings
	const float HalfRim = RimDiameter * 0.5f;
	ScoreZone->SetBoxExtent(FVector(HalfRim - 2.0f, HalfRim - 2.0f, 10.0f));
	ScoreZone->SetRelativeLocation(FVector(0.0f, 0.0f, Height));

	RimDetector->SetBoxExtent(FVector(HalfRim + 3.0f, HalfRim + 3.0f, 5.0f));
	RimDetector->SetRelativeLocation(FVector(0.0f, 0.0f, Height + 5.0f));

	ScoreZone->OnComponentBeginOverlap.AddDynamic(this, &AUWHoop::OnScoreZoneOverlapBegin);
	RimDetector->OnComponentBeginOverlap.AddDynamic(this, &AUWHoop::OnRimOverlapBegin);

	// Periodically clear stale rim touch entries
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(
			RimClearTimerHandle,
			this,
			&AUWHoop::ClearStaleRimTouches,
			5.0f,
			true
		);
	}
}

void AUWHoop::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWHoop, TotalPoints);
	DOREPLIFETIME(AUWHoop, TotalBaskets);
}

void AUWHoop::OnScoreZoneOverlapBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == this)
	{
		return;
	}

	if (!HasAuthority())
	{
		return;
	}

	if (IsDisabled() || !IsActive())
	{
		return;
	}

	if (!IsBallActor(OtherActor))
	{
		return;
	}

	// Cooldown check
	if (GetWorld())
	{
		const float CurrentTime = GetWorld()->GetTimeSeconds();
		if ((CurrentTime - LastScoreTime) < ScoreCooldown)
		{
			return;
		}
	}

	// Check if ball is entering from above
	if (!IsEnteringFromAbove(OtherActor))
	{
		return;
	}

	ProcessScore(OtherActor);
}

void AUWHoop::OnRimOverlapBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == this)
	{
		return;
	}

	if (IsBallActor(OtherActor))
	{
		RimTouchedActors.Add(OtherActor);
	}
}

bool AUWHoop::IsBallActor(AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	if (const IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(Actor))
	{
		FGameplayTagContainer ActorTags;
		TagInterface->GetOwnedGameplayTags(ActorTags);

		static const FGameplayTag BallTag = FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Object.Ball")), false);
		if (BallTag.IsValid())
		{
			return ActorTags.HasTag(BallTag);
		}
	}

	return Actor->GetClass()->GetName().Contains(TEXT("Ball"));
}

bool AUWHoop::IsEnteringFromAbove(AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	// Check velocity: ball should be moving downward
	UPrimitiveComponent* PrimComp = Cast<UPrimitiveComponent>(Actor->GetRootComponent());
	if (PrimComp && PrimComp->IsSimulatingPhysics())
	{
		const FVector Velocity = PrimComp->GetPhysicsLinearVelocity();
		return Velocity.Z < 0.0f; // Moving downward
	}

	// Check projectile movement component
	UProjectileMovementComponent* ProjComp = Actor->FindComponentByClass<UProjectileMovementComponent>();
	if (ProjComp)
	{
		return ProjComp->Velocity.Z < 0.0f;
	}

	// If no physics, check if ball is above the hoop
	return Actor->GetActorLocation().Z > (GetActorLocation().Z + Height);
}

void AUWHoop::ProcessScore(AActor* ScoringActor)
{
	if (GetWorld())
	{
		LastScoreTime = GetWorld()->GetTimeSeconds();
	}

	// Check for swish (no rim contact)
	const bool bIsSwish = !RimTouchedActors.Contains(ScoringActor);

	const int32 Points = ScoreValue + (bIsSwish ? BonusForSwish : 0);
	TotalPoints += Points;
	TotalBaskets++;

	// Clear this actor from rim tracking
	RimTouchedActors.Remove(ScoringActor);

	OnBasketScored.Broadcast(this, ScoringActor, Points, bIsSwish);
	K2_OnBasketScored(ScoringActor, Points, bIsSwish);
	K2_PlayScoreEffect(bIsSwish);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Scored"));
	Payload.bBoolValue = true;
	Payload.Value = static_cast<float>(Points);
	Payload.RelatedActor = ScoringActor;
	Payload.CustomFloats.Add(FName(TEXT("TeamID")), static_cast<float>(TeamID));
	Payload.CustomFloats.Add(FName(TEXT("Swish")), bIsSwish ? 1.0f : 0.0f);
	Payload.CustomFloats.Add(FName(TEXT("TotalPoints")), static_cast<float>(TotalPoints));
	SendSignal(FName(TEXT("Scored")), Payload);

	UE_LOG(LogUWObjects, Log, TEXT("Hoop %s: Basket scored by %s! %d points%s (Total: %d)"),
		*GetName(), *ScoringActor->GetName(), Points,
		bIsSwish ? TEXT(" (SWISH!)") : TEXT(""), TotalPoints);
}

void AUWHoop::ClearStaleRimTouches()
{
	// Remove entries for destroyed actors
	for (auto It = RimTouchedActors.CreateIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			It.RemoveCurrent();
		}
	}
}

void AUWHoop::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("SetTeam")))
	{
		TeamID = static_cast<int32>(Payload.Value);
	}
	else if (SignalName == FName(TEXT("Reset")))
	{
		Reset();
	}
}

void AUWHoop::Reset()
{
	Super::Reset();

	TotalPoints = 0;
	TotalBaskets = 0;
	LastScoreTime = -100.0f;
	RimTouchedActors.Empty();
}
