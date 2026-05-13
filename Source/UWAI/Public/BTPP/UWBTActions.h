// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BTPP/UWBTNode.h"
#include "BTPP/UWBTPPTypes.h"
#include "UWBTActions.generated.h"

class AAIController;
class APawn;
class UAnimMontage;

/**
 * Move pawn to a navmesh-resolved destination, returning Running while moving.
 *
 * Param keys:
 *   TargetKey       (Name)    — blackboard key holding a FVector destination.
 *   ActorKey        (Name)    — alternative: blackboard key holding an AActor* target.
 *   AcceptanceRadius(float)   — finish radius (default 50).
 *   bUsePathfinding (bool)    — default true.
 *
 * Owning pawn is resolved via tree component owner ⇒ AIController ⇒ Pawn.
 */
UCLASS(BlueprintType)
class UWAI_API UUWBTMoveToAction : public UUWBTNode
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|MoveTo")
	FName TargetKey = TEXT("TargetLocation");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|MoveTo")
	FName ActorKey = TEXT("TargetActor");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|MoveTo")
	float AcceptanceRadius = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|MoveTo")
	bool bUsePathfinding = true;

	virtual void SetConfig(const FUWBTNodeConfig& Config) override;
	virtual void OnHalt() override;

protected:
	virtual EUWBTNodeStatus ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard) override;

	APawn* ResolveControlledPawn() const;
	AAIController* ResolveAIController() const;

private:
	UPROPERTY(Transient)
	bool bRequestIssued = false;

	UPROPERTY(Transient)
	int32 ActiveRequestID = INDEX_NONE;
};

/**
 * Play an anim montage on the owning character's mesh.
 *
 * Param keys:
 *   Montage     (String) — path to UAnimMontage.
 *   PlayRate    (float)  — default 1.0.
 *   bWaitFinish (bool)   — Running until montage completes (default true).
 */
UCLASS(BlueprintType)
class UWAI_API UUWBTPlayAnimAction : public UUWBTNode
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|PlayAnim")
	FSoftObjectPath MontagePath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|PlayAnim")
	float PlayRate = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|PlayAnim")
	bool bWaitFinish = true;

	virtual void SetConfig(const FUWBTNodeConfig& Config) override;
	virtual void OnHalt() override;

protected:
	virtual EUWBTNodeStatus ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard) override;

private:
	UPROPERTY(Transient)
	TWeakObjectPtr<UAnimMontage> CachedMontage;

	UPROPERTY(Transient)
	float Elapsed = 0.f;

	UPROPERTY(Transient)
	float Duration = 0.f;
};

/**
 * Write a blackboard entry. Always returns Success.
 *
 * Param keys: Key (Name), Value (string).
 * Type prefix is detected: "f:" float, "v:" "x,y,z" vector, default string.
 */
UCLASS(BlueprintType)
class UWAI_API UUWBTSetBlackboardValueAction : public UUWBTNode
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|SetBB")
	FName Key;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|SetBB")
	FString Value;

	virtual void SetConfig(const FUWBTNodeConfig& Config) override;

protected:
	virtual EUWBTNodeStatus ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard) override;
};

/**
 * Sleep for WaitTime seconds (Running until then, then Success).
 * Param key: WaitTime (float).
 */
UCLASS(BlueprintType)
class UWAI_API UUWBTWaitAction : public UUWBTNode
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|Wait")
	float WaitTime = 1.f;

	virtual void SetConfig(const FUWBTNodeConfig& Config) override;
	virtual void OnHalt() override;

protected:
	virtual EUWBTNodeStatus ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard) override;

private:
	UPROPERTY(Transient)
	float Elapsed = 0.f;
};

/**
 * Debug log. Param keys: Message (string), Verbosity ("Log"|"Warning"|"Error").
 * Always Success.
 */
UCLASS(BlueprintType)
class UWAI_API UUWBTLogAction : public UUWBTNode
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|Log")
	FString Message;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|Log")
	FName Verbosity = TEXT("Log");

	virtual void SetConfig(const FUWBTNodeConfig& Config) override;

protected:
	virtual EUWBTNodeStatus ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard) override;
};
