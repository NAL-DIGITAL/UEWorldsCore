// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWTargetDummy.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UWObjects.h"

AUWTargetDummy::AUWTargetDummy()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // Only tick when moving
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	TargetMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TargetMesh"));
	TargetMesh->SetupAttachment(Root);
	TargetMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));

	HitBox = CreateDefaultSubobject<UBoxComponent>(TEXT("HitBox"));
	HitBox->SetupAttachment(TargetMesh);
	HitBox->SetBoxExtent(FVector(50.0f, 50.0f, 75.0f));
	HitBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	HitBox->SetGenerateOverlapEvents(true);
}

void AUWTargetDummy::BeginPlay()
{
	Super::BeginPlay();

	CurrentHealth = MaxHealth;
	OriginLocation = GetActorLocation();

	if (bMoving)
	{
		SetActorTickEnabled(true);
	}
}

void AUWTargetDummy::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWTargetDummy, bIsHit);
	DOREPLIFETIME(AUWTargetDummy, CurrentHealth);
	DOREPLIFETIME(AUWTargetDummy, TotalPoints);
}

void AUWTargetDummy::OnRep_IsHit()
{
	if (bIsHit)
	{
		K2_OnTargetHit(nullptr, 0.0f);
	}
}

void AUWTargetDummy::OnRep_CurrentHealth()
{
	if (CurrentHealth <= 0.0f)
	{
		K2_OnTargetDestroyed();
	}
}

void AUWTargetDummy::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bMoving || bIsHit || !HasAuthority())
	{
		return;
	}

	// Ping-pong movement
	CurrentMoveOffset += MoveSpeed * MoveDirection * DeltaTime;

	if (FMath::Abs(CurrentMoveOffset) > MoveRange)
	{
		CurrentMoveOffset = FMath::Clamp(CurrentMoveOffset, -MoveRange, MoveRange);
		MoveDirection = -MoveDirection;
	}

	FVector NewLocation = OriginLocation;
	// Move along the actor's right vector
	NewLocation += GetActorRightVector() * CurrentMoveOffset;
	SetActorLocation(NewLocation);
}

float AUWTargetDummy::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
	AController* EventInstigator, AActor* DamageCauser)
{
	const float ActualDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);

	if (HasAuthority())
	{
		ProcessHit(ActualDamage, DamageCauser);
	}

	return ActualDamage;
}

void AUWTargetDummy::ApplyDamageToTarget(float DamageAmount, AActor* DamageInstigator)
{
	if (!HasAuthority())
	{
		return;
	}

	ProcessHit(DamageAmount, DamageInstigator);
}

void AUWTargetDummy::ProcessHit(float DamageAmount, AActor* DamageInstigator)
{
	if (bIsHit || IsDisabled() || !IsActive())
	{
		return;
	}

	CurrentHealth = FMath::Max(0.0f, CurrentHealth - DamageAmount);

	// Award points for hit
	TotalPoints += PointValue;

	OnTargetHit.Broadcast(this, DamageInstigator, DamageAmount);
	K2_OnTargetHit(DamageInstigator, DamageAmount);

	// Send hit signal
	FUWSignalPayload HitPayload;
	HitPayload.SignalName = FName(TEXT("TargetHit"));
	HitPayload.bBoolValue = true;
	HitPayload.Value = static_cast<float>(PointValue);
	HitPayload.RelatedActor = DamageInstigator;
	HitPayload.Location = GetActorLocation();
	HitPayload.CustomFloats.Add(FName(TEXT("Damage")), DamageAmount);
	HitPayload.CustomFloats.Add(FName(TEXT("HealthPercent")), GetHealthPercent());
	SendSignal(FName(TEXT("TargetHit")), HitPayload);

	UE_LOG(LogUWObjects, Verbose, TEXT("TargetDummy %s: Hit by %s for %.1f damage (HP: %.1f/%.1f, Points: %d)"),
		*GetName(),
		DamageInstigator ? *DamageInstigator->GetName() : TEXT("NULL"),
		DamageAmount, CurrentHealth, MaxHealth, TotalPoints);

	// Check if destroyed
	if (CurrentHealth <= 0.0f)
	{
		bIsHit = true;

		OnTargetDestroyed.Broadcast(this);
		K2_OnTargetDestroyed();

		// Send destroyed signal
		FUWSignalPayload DestroyPayload;
		DestroyPayload.SignalName = FName(TEXT("TargetDestroyed"));
		DestroyPayload.bBoolValue = true;
		DestroyPayload.Value = static_cast<float>(TotalPoints);
		DestroyPayload.RelatedActor = DamageInstigator;
		SendSignal(FName(TEXT("TargetDestroyed")), DestroyPayload);

		// Hide the target
		if (TargetMesh)
		{
			TargetMesh->SetVisibility(false);
		}

		UE_LOG(LogUWObjects, Log, TEXT("TargetDummy %s: Destroyed!"), *GetName());

		// Schedule reset if applicable
		if (bResetAfterHit && GetWorld())
		{
			GetWorld()->GetTimerManager().SetTimer(
				ResetTimerHandle,
				this,
				&AUWTargetDummy::ResetTarget,
				ResetDelay,
				false
			);
		}
	}
	else if (bResetAfterHit)
	{
		// For non-lethal hits, mark as hit and schedule reset
		bIsHit = true;

		if (TargetMesh)
		{
			TargetMesh->SetVisibility(false);
		}

		if (GetWorld())
		{
			GetWorld()->GetTimerManager().SetTimer(
				ResetTimerHandle,
				this,
				&AUWTargetDummy::ResetTarget,
				ResetDelay,
				false
			);
		}
	}
}

void AUWTargetDummy::ResetTarget()
{
	if (!HasAuthority())
	{
		return;
	}

	bIsHit = false;
	CurrentHealth = MaxHealth;

	if (TargetMesh)
	{
		TargetMesh->SetVisibility(true);
	}

	OnTargetReset.Broadcast(this);
	K2_OnTargetReset();

	// Send reset signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("TargetReset"));
	Payload.bBoolValue = true;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("TargetReset")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("TargetDummy %s: Reset"), *GetName());
}

void AUWTargetDummy::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Hit")))
	{
		ApplyDamageToTarget(Payload.Value, Sender);
	}
	else if (SignalName == FName(TEXT("Reset")))
	{
		ResetTarget();
	}
	else if (SignalName == FName(TEXT("SetMoving")))
	{
		bMoving = Payload.bBoolValue;
		SetActorTickEnabled(bMoving && !bIsHit);
	}
}

void AUWTargetDummy::Reset()
{
	Super::Reset();

	bIsHit = false;
	CurrentHealth = MaxHealth;
	TotalPoints = 0;
	CurrentMoveOffset = 0.0f;
	MoveDirection = 1.0f;

	if (TargetMesh)
	{
		TargetMesh->SetVisibility(true);
	}

	SetActorLocation(OriginLocation);
	SetActorTickEnabled(bMoving);

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(ResetTimerHandle);
	}
}
