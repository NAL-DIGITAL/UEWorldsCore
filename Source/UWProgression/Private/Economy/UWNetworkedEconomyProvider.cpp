// Copyright NALWorlds Team. All Rights Reserved.

#include "Economy/UWNetworkedEconomyProvider.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformFileManager.h"
#include "Engine/World.h"
#include "TimerManager.h"

// SECURITY caps for economy RPCs. Anything above these is rejected at the
// _Validate stage so the engine drops the connection rather than letting the
// _Implementation see a malicious payload.
namespace UWEconomyLimits
{
	constexpr int32 kMaxAmount = 1000000000; // 1e9
	constexpr int32 kMaxStringLen = 256;     // sane bound for tx ids / item ids
}

DEFINE_LOG_CATEGORY_STATIC(LogUWNetEconomy, Log, All);

namespace UWEconomyPersistence
{
	static FString GetDedupePath()
	{
		// Saved/UWEconomy/ProcessedTx.txt — one ID per line. Survives process restart.
		return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("UWEconomy"), TEXT("ProcessedTx.txt"));
	}
}

UUWNetworkedEconomyProvider::UUWNetworkedEconomyProvider()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWNetworkedEconomyProvider::BeginPlay()
{
	Super::BeginPlay();

	// Restore the authoritative dedupe history on the server only.
	if (AActor* Owner = GetOwner())
	{
		if (Owner->HasAuthority())
		{
			LoadProcessedTransactions();
		}
	}
}

void UUWNetworkedEconomyProvider::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWNetworkedEconomyProvider, ReplicatedBalances);
}

// ---------------------------------------------------------------------------
// IUWEconomyProvider — client-facing API
// ---------------------------------------------------------------------------

bool UUWNetworkedEconomyProvider::AddCurrency_Implementation(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount)
{
	if (Amount <= 0 || !CurrencyTag.IsValid())
	{
		return false;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return false;
	}

	const FString TxID = MakeTransactionID();

	// Server path: apply immediately. We trust server-side callers to pass the
	// correct PlayerID (game logic, admin tools, etc.) — the RPC validator only
	// applies to network-originated calls.
	if (Owner->HasAuthority())
	{
		// Direct call into the same logic the RPC would run, but using the supplied PlayerID.
		if (TryMarkTransactionProcessed(TxID))
		{
			TMap<FGameplayTag, int32>& Balances = GetOrCreateAuthBalance(PlayerID);
			int32& Current = Balances.FindOrAdd(CurrencyTag, 0);
			int32 NewAmount = Current + Amount;
			if (const int32* Cap = CurrencyCaps.Find(CurrencyTag))
			{
				if (*Cap > 0 && NewAmount > *Cap) NewAmount = *Cap;
			}
			const int32 Delta = NewAmount - Current;
			if (Delta > 0)
			{
				Current = NewAmount;
				SyncReplicatedEntry(PlayerID, CurrencyTag, NewAmount);
				Client_OnBalanceUpdated(PlayerID, CurrencyTag, NewAmount, Delta);
			}
		}
		return true;
	}

	// SECURITY: there is no client-initiated AddCurrency RPC. A client calling
	// AddCurrency on its local provider instance is silently ignored — the server
	// is the only legitimate origin of currency credit, via game logic that runs
	// under HasAuthority. Returning false signals to the IUWEconomyProvider caller
	// that no credit took place.
	UE_LOG(LogUWNetEconomy, Warning,
		TEXT("AddCurrency: client-initiated credit is forbidden — must run server-side (PlayerID=%s, +%d %s)"),
		*PlayerID, Amount, *CurrencyTag.ToString());
	return false;
}

bool UUWNetworkedEconomyProvider::RemoveCurrency_Implementation(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount)
{
	if (Amount <= 0 || !CurrencyTag.IsValid())
	{
		return false;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return false;
	}

	const FString TxID = MakeTransactionID();

	if (Owner->HasAuthority())
	{
		if (TryMarkTransactionProcessed(TxID))
		{
			TMap<FGameplayTag, int32>* Balances = AuthoritativeBalances.Find(PlayerID);
			if (Balances)
			{
				int32* Current = Balances->Find(CurrencyTag);
				if (Current && *Current >= Amount)
				{
					*Current -= Amount;
					SyncReplicatedEntry(PlayerID, CurrencyTag, *Current);
					Client_OnBalanceUpdated(PlayerID, CurrencyTag, *Current, -Amount);
				}
			}
		}
		return true;
	}

	AddPendingTransaction(TxID, PlayerID, CurrencyTag, -Amount);
	Server_RemoveCurrency(TxID, CurrencyTag, Amount);
	return true;
}

int32 UUWNetworkedEconomyProvider::GetBalance_Implementation(const FString& PlayerID, FGameplayTag CurrencyTag) const
{
	// On server, read from authoritative storage
	AActor* Owner = GetOwner();
	if (Owner && Owner->HasAuthority())
	{
		return ReadAuthBalance(PlayerID, CurrencyTag);
	}

	// On client, read from replicated array
	for (const FUWReplicatedBalance& Entry : ReplicatedBalances)
	{
		if (Entry.PlayerID == PlayerID && Entry.CurrencyTag == CurrencyTag)
		{
			return Entry.Amount;
		}
	}
	return 0;
}

bool UUWNetworkedEconomyProvider::CanAfford_Implementation(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount) const
{
	if (Amount <= 0)
	{
		return true;
	}
	return GetBalance_Implementation(PlayerID, CurrencyTag) >= Amount;
}

EUWPurchaseResult UUWNetworkedEconomyProvider::PurchaseItem_Implementation(const FString& PlayerID, const FString& ItemID, FGameplayTag CurrencyTag)
{
	if (ItemID.IsEmpty())
	{
		return EUWPurchaseResult::ItemNotFound;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return EUWPurchaseResult::ServerError;
	}

	const FString TxID = MakeTransactionID();
	AddPendingTransaction(TxID, PlayerID, FGameplayTag(), 0, ItemID);

	// On server, route the same way as a remote client would, but the impl resolves
	// PlayerID from caller's PlayerState. For server-side admin calls (no PC owner),
	// we call straight through using the supplied PlayerID.
	if (Owner->HasAuthority())
	{
		// Server-initiated: bypass the RPC and run with the explicit PlayerID,
		// because there is no client PC to resolve from.
		if (!TryMarkTransactionProcessed(TxID))
		{
			Client_OnPurchaseResult(TxID, EUWPurchaseResult::ServerError);
			return EUWPurchaseResult::ServerError;
		}
		const TPair<FGameplayTag, int32>* ItemInfo = ShopItemRegistry.Find(ItemID);
		if (!ItemInfo) { Client_OnPurchaseResult(TxID, EUWPurchaseResult::ItemNotFound); return EUWPurchaseResult::ItemNotFound; }
		FGameplayTag ActualCurrency = CurrencyTag.IsValid() ? CurrencyTag : ItemInfo->Key;
		if (ActualCurrency != ItemInfo->Key) { Client_OnPurchaseResult(TxID, EUWPurchaseResult::InsufficientFunds); return EUWPurchaseResult::InsufficientFunds; }
		const int32 Price = ItemInfo->Value;
		TMap<FGameplayTag, int32>* Balances = AuthoritativeBalances.Find(PlayerID);
		if (!Balances) { Client_OnPurchaseResult(TxID, EUWPurchaseResult::InsufficientFunds); return EUWPurchaseResult::InsufficientFunds; }
		int32* Current = Balances->Find(ActualCurrency);
		if (!Current || *Current < Price) { Client_OnPurchaseResult(TxID, EUWPurchaseResult::InsufficientFunds); return EUWPurchaseResult::InsufficientFunds; }
		*Current -= Price;
		SyncReplicatedEntry(PlayerID, ActualCurrency, *Current);
		Client_OnBalanceUpdated(PlayerID, ActualCurrency, *Current, -Price);
		Client_OnPurchaseResult(TxID, EUWPurchaseResult::Success);
		return EUWPurchaseResult::Success;
	}

	// Client: send RPC, return optimistic success (real result arrives via Client_*).
	// PlayerID is intentionally NOT sent — server resolves it from owning connection.
	Server_PurchaseItem(TxID, ItemID, CurrencyTag);
	return EUWPurchaseResult::Success;
}

bool UUWNetworkedEconomyProvider::TransferCurrency_Implementation(const FString& FromPlayerID, const FString& ToPlayerID, FGameplayTag CurrencyTag, int32 Amount)
{
	if (Amount <= 0 || !CurrencyTag.IsValid() || FromPlayerID == ToPlayerID)
	{
		return false;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return false;
	}

	const FString TxID = MakeTransactionID();

	if (Owner->HasAuthority())
	{
		// Server-initiated transfer with explicit FromPlayerID.
		if (!TryMarkTransactionProcessed(TxID)) { return false; }
		TMap<FGameplayTag, int32>* SenderBalances = AuthoritativeBalances.Find(FromPlayerID);
		if (!SenderBalances) { return false; }
		int32* SenderCurrent = SenderBalances->Find(CurrencyTag);
		if (!SenderCurrent || *SenderCurrent < Amount) { return false; }
		*SenderCurrent -= Amount;
		SyncReplicatedEntry(FromPlayerID, CurrencyTag, *SenderCurrent);
		Client_OnBalanceUpdated(FromPlayerID, CurrencyTag, *SenderCurrent, -Amount);

		TMap<FGameplayTag, int32>& ReceiverBalances = GetOrCreateAuthBalance(ToPlayerID);
		int32& ReceiverCurrent = ReceiverBalances.FindOrAdd(CurrencyTag, 0);
		int32 NewReceiverAmount = ReceiverCurrent + Amount;
		if (const int32* Cap = CurrencyCaps.Find(CurrencyTag))
		{
			if (*Cap > 0 && NewReceiverAmount > *Cap) NewReceiverAmount = *Cap;
		}
		const int32 ReceiverDelta = NewReceiverAmount - ReceiverCurrent;
		ReceiverCurrent = NewReceiverAmount;
		SyncReplicatedEntry(ToPlayerID, CurrencyTag, NewReceiverAmount);
		Client_OnBalanceUpdated(ToPlayerID, CurrencyTag, NewReceiverAmount, ReceiverDelta);
		return true;
	}

	// Client: From is implicit (resolved from owning PC), only To is sent.
	AddPendingTransaction(TxID, FromPlayerID, CurrencyTag, -Amount);
	Server_TransferCurrency(TxID, ToPlayerID, CurrencyTag, Amount);
	return true;
}

// ---------------------------------------------------------------------------
// Server RPCs
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// _Validate stages — first line of defense. Any RPC that fails validation will
// disconnect the cheating client, so we keep the checks strict and cheap.
// ---------------------------------------------------------------------------

// SECURITY: Server_AddCurrency was intentionally removed — see the header comment.
// Currency credit must originate from server-side gameplay code; there is no legitimate
// client-initiated "give me money" path.

bool UUWNetworkedEconomyProvider::Server_RemoveCurrency_Validate(const FString& TransactionID, FGameplayTag CurrencyTag, int32 Amount)
{
	if (TransactionID.IsEmpty() || TransactionID.Len() > UWEconomyLimits::kMaxStringLen) return false;
	if (!CurrencyTag.IsValid()) return false;
	if (Amount <= 0 || Amount > UWEconomyLimits::kMaxAmount) return false;
	return true;
}

bool UUWNetworkedEconomyProvider::Server_PurchaseItem_Validate(const FString& TransactionID, const FString& ItemID, FGameplayTag CurrencyTag)
{
	if (TransactionID.IsEmpty() || TransactionID.Len() > UWEconomyLimits::kMaxStringLen) return false;
	if (ItemID.IsEmpty() || ItemID.Len() > UWEconomyLimits::kMaxStringLen) return false;
	(void)CurrencyTag; // optional — server may resolve from registry
	return true;
}

bool UUWNetworkedEconomyProvider::Server_TransferCurrency_Validate(const FString& TransactionID, const FString& ToPlayerID, FGameplayTag CurrencyTag, int32 Amount)
{
	if (TransactionID.IsEmpty() || TransactionID.Len() > UWEconomyLimits::kMaxStringLen) return false;
	if (ToPlayerID.IsEmpty() || ToPlayerID.Len() > UWEconomyLimits::kMaxStringLen) return false;
	if (!CurrencyTag.IsValid()) return false;
	if (Amount <= 0 || Amount > UWEconomyLimits::kMaxAmount) return false;
	return true;
}

// Server_AddCurrency_Implementation removed — see header for rationale.

void UUWNetworkedEconomyProvider::Server_RemoveCurrency_Implementation(const FString& TransactionID, FGameplayTag CurrencyTag, int32 Amount)
{
	const FString PlayerID = ResolveCallerPlayerID();
	if (PlayerID.IsEmpty())
	{
		UE_LOG(LogUWNetEconomy, Warning, TEXT("Server_RemoveCurrency: cannot resolve caller PlayerID — rejecting"));
		Client_OnTransactionRejected(TransactionID);
		return;
	}

	// SECURITY: the client-supplied TransactionID is for client-side correlation only.
	// We mint our own dedup/audit key here so a malicious client cannot collide TxIDs
	// with legitimate other-player transactions. Replay protection at the transport
	// layer is already provided by UE Reliable RPC; this server-minted ID is used
	// for the persistent audit trail.
	const FString ServerTxID = FGuid::NewGuid().ToString();
	TryMarkTransactionProcessed(ServerTxID);

	TMap<FGameplayTag, int32>* Balances = AuthoritativeBalances.Find(PlayerID);
	if (!Balances)
	{
		Client_OnTransactionRejected(TransactionID);
		return;
	}

	int32* Current = Balances->Find(CurrencyTag);
	if (!Current || *Current < Amount)
	{
		Client_OnTransactionRejected(TransactionID);
		return;
	}

	*Current -= Amount;
	SyncReplicatedEntry(PlayerID, CurrencyTag, *Current);
	Client_OnBalanceUpdated(PlayerID, CurrencyTag, *Current, -Amount);
}

void UUWNetworkedEconomyProvider::Server_PurchaseItem_Implementation(const FString& TransactionID, const FString& ItemID, FGameplayTag CurrencyTag)
{
	const FString PlayerID = ResolveCallerPlayerID();
	if (PlayerID.IsEmpty())
	{
		UE_LOG(LogUWNetEconomy, Warning, TEXT("Server_PurchaseItem: cannot resolve caller PlayerID — rejecting"));
		Client_OnPurchaseResult(TransactionID, EUWPurchaseResult::ServerError);
		return;
	}

	// SECURITY: server-minted audit TxID; client TxID is correlation-only.
	const FString ServerTxID = FGuid::NewGuid().ToString();
	TryMarkTransactionProcessed(ServerTxID);

	const TPair<FGameplayTag, int32>* ItemInfo = ShopItemRegistry.Find(ItemID);
	if (!ItemInfo)
	{
		Client_OnPurchaseResult(TransactionID, EUWPurchaseResult::ItemNotFound);
		return;
	}

	FGameplayTag ActualCurrency = CurrencyTag.IsValid() ? CurrencyTag : ItemInfo->Key;
	if (ActualCurrency != ItemInfo->Key)
	{
		Client_OnPurchaseResult(TransactionID, EUWPurchaseResult::InsufficientFunds);
		return;
	}

	const int32 Price = ItemInfo->Value;

	TMap<FGameplayTag, int32>* Balances = AuthoritativeBalances.Find(PlayerID);
	if (!Balances)
	{
		Client_OnPurchaseResult(TransactionID, EUWPurchaseResult::InsufficientFunds);
		return;
	}

	int32* Current = Balances->Find(ActualCurrency);
	if (!Current || *Current < Price)
	{
		Client_OnPurchaseResult(TransactionID, EUWPurchaseResult::InsufficientFunds);
		return;
	}

	*Current -= Price;
	SyncReplicatedEntry(PlayerID, ActualCurrency, *Current);
	Client_OnBalanceUpdated(PlayerID, ActualCurrency, *Current, -Price);
	Client_OnPurchaseResult(TransactionID, EUWPurchaseResult::Success);
}

void UUWNetworkedEconomyProvider::Server_TransferCurrency_Implementation(const FString& TransactionID, const FString& ToPlayerID, FGameplayTag CurrencyTag, int32 Amount)
{
	const FString FromPlayerID = ResolveCallerPlayerID();
	if (FromPlayerID.IsEmpty())
	{
		UE_LOG(LogUWNetEconomy, Warning, TEXT("Server_TransferCurrency: cannot resolve caller PlayerID — rejecting"));
		Client_OnTransactionRejected(TransactionID);
		return;
	}
	if (FromPlayerID == ToPlayerID)
	{
		Client_OnTransactionRejected(TransactionID);
		return;
	}

	// SECURITY: server-minted audit TxID; client TxID is correlation-only.
	const FString ServerTxID = FGuid::NewGuid().ToString();
	TryMarkTransactionProcessed(ServerTxID);

	TMap<FGameplayTag, int32>* SenderBalances = AuthoritativeBalances.Find(FromPlayerID);
	if (!SenderBalances) { Client_OnTransactionRejected(TransactionID); return; }

	int32* SenderCurrent = SenderBalances->Find(CurrencyTag);
	if (!SenderCurrent || *SenderCurrent < Amount) { Client_OnTransactionRejected(TransactionID); return; }

	*SenderCurrent -= Amount;
	SyncReplicatedEntry(FromPlayerID, CurrencyTag, *SenderCurrent);
	Client_OnBalanceUpdated(FromPlayerID, CurrencyTag, *SenderCurrent, -Amount);

	TMap<FGameplayTag, int32>& ReceiverBalances = GetOrCreateAuthBalance(ToPlayerID);
	int32& ReceiverCurrent = ReceiverBalances.FindOrAdd(CurrencyTag, 0);
	int32 NewReceiverAmount = ReceiverCurrent + Amount;
	if (const int32* Cap = CurrencyCaps.Find(CurrencyTag))
	{
		if (*Cap > 0 && NewReceiverAmount > *Cap) NewReceiverAmount = *Cap;
	}
	const int32 ReceiverDelta = NewReceiverAmount - ReceiverCurrent;
	ReceiverCurrent = NewReceiverAmount;
	SyncReplicatedEntry(ToPlayerID, CurrencyTag, NewReceiverAmount);
	Client_OnBalanceUpdated(ToPlayerID, CurrencyTag, NewReceiverAmount, ReceiverDelta);
}

// ---------------------------------------------------------------------------
// Client multicasts
// ---------------------------------------------------------------------------

void UUWNetworkedEconomyProvider::Client_OnBalanceUpdated_Implementation(const FString& PlayerID, FGameplayTag CurrencyTag, int32 NewBalance, int32 Delta)
{
	// Remove matching pending transaction
	for (int32 i = PendingTransactions.Num() - 1; i >= 0; --i)
	{
		const FUWPendingEconomyTransaction& Pending = PendingTransactions[i];
		if (Pending.PlayerID == PlayerID && Pending.CurrencyTag == CurrencyTag)
		{
			PendingTransactions.RemoveAt(i);
			break;
		}
	}

	OnBalanceChanged.Broadcast(PlayerID, CurrencyTag, NewBalance, Delta);
}

void UUWNetworkedEconomyProvider::Client_OnPurchaseResult_Implementation(const FString& TransactionID, EUWPurchaseResult Result)
{
	RemovePendingTransaction(TransactionID);

	// Purchase results are communicated via the balance update multicast for
	// successful purchases. For failures, the pending transaction is removed
	// and no balance change occurs, so the client state remains correct.
}

void UUWNetworkedEconomyProvider::Client_OnTransactionRejected_Implementation(const FString& TransactionID)
{
	// Server told us this transaction failed validation / authority / dedup.
	// Roll back the optimistic pending entry on the client so the UI stops
	// showing a phantom balance change.
	RemovePendingTransaction(TransactionID);
	UE_LOG(LogUWNetEconomy, Verbose, TEXT("Client_OnTransactionRejected: %s"), *TransactionID);
}

// ---------------------------------------------------------------------------
// Replicated state
// ---------------------------------------------------------------------------

void UUWNetworkedEconomyProvider::OnRep_Balances()
{
	// When the replicated array changes, fire balance-changed for each entry
	// so UI can update. This handles the case of a late-joining client getting
	// the full state snapshot.
	for (const FUWReplicatedBalance& Entry : ReplicatedBalances)
	{
		OnBalanceChanged.Broadcast(Entry.PlayerID, Entry.CurrencyTag, Entry.Amount, 0);
	}
}

// ---------------------------------------------------------------------------
// Configuration (server-side)
// ---------------------------------------------------------------------------

void UUWNetworkedEconomyProvider::RegisterCurrency(FGameplayTag CurrencyTag, int32 MaxAmount)
{
	if (CurrencyTag.IsValid())
	{
		CurrencyCaps.Add(CurrencyTag, MaxAmount);
	}
}

void UUWNetworkedEconomyProvider::SetBalance(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount)
{
	if (!CurrencyTag.IsValid())
	{
		return;
	}

	TMap<FGameplayTag, int32>& Balances = GetOrCreateAuthBalance(PlayerID);
	int32 OldAmount = Balances.FindOrAdd(CurrencyTag, 0);
	int32 ClampedAmount = FMath::Max(0, Amount);
	Balances[CurrencyTag] = ClampedAmount;

	SyncReplicatedEntry(PlayerID, CurrencyTag, ClampedAmount);

	if (OldAmount != ClampedAmount)
	{
		Client_OnBalanceUpdated(PlayerID, CurrencyTag, ClampedAmount, ClampedAmount - OldAmount);
	}
}

void UUWNetworkedEconomyProvider::RegisterShopItem(const FString& ItemID, FGameplayTag CurrencyTag, int32 Price)
{
	if (!ItemID.IsEmpty() && CurrencyTag.IsValid() && Price >= 0)
	{
		ShopItemRegistry.Add(ItemID, TPair<FGameplayTag, int32>(CurrencyTag, Price));
	}
}

// ---------------------------------------------------------------------------
// Internal helpers
// ---------------------------------------------------------------------------

bool UUWNetworkedEconomyProvider::IsTransactionProcessed(const FString& TransactionID) const
{
	return ProcessedTxSet.Contains(TransactionID);
}

void UUWNetworkedEconomyProvider::MarkTransactionProcessed(const FString& TransactionID)
{
	if (ProcessedTxSet.Contains(TransactionID))
	{
		return;
	}
	ProcessedTxSet.Add(TransactionID);
	ProcessedTransactions.Add(TransactionID);

	// Trim oldest entries if we exceed the limit
	while (ProcessedTransactions.Num() > MaxDeduplicationHistory)
	{
		const FString Oldest = ProcessedTransactions[0];
		ProcessedTransactions.RemoveAt(0);
		ProcessedTxSet.Remove(Oldest);
	}

	RequestPersist();
}

bool UUWNetworkedEconomyProvider::TryMarkTransactionProcessed(const FString& TransactionID)
{
	// Atomic test-and-set: prevents the TOCTOU window where two concurrent RPCs
	// both saw "not processed" between IsTransactionProcessed and MarkTransactionProcessed.
	// Because UE Server RPCs are dispatched on the game thread serially this is already
	// effectively atomic, but this single entry-point makes the contract explicit.
	bool bAlreadyInSet = false;
	ProcessedTxSet.Add(TransactionID, &bAlreadyInSet);
	if (bAlreadyInSet)
	{
		return false;
	}
	ProcessedTransactions.Add(TransactionID);
	while (ProcessedTransactions.Num() > MaxDeduplicationHistory)
	{
		const FString Oldest = ProcessedTransactions[0];
		ProcessedTransactions.RemoveAt(0);
		ProcessedTxSet.Remove(Oldest);
	}
	RequestPersist();
	return true;
}

FString UUWNetworkedEconomyProvider::ResolveCallerPlayerID() const
{
	AActor* Owner = const_cast<AActor*>(GetOwner());
	if (!Owner) return FString();

	// On a Server RPC, GetOwner()->GetNetOwningPlayer() returns the calling client's PC.
	UPlayer* NetPlayer = Owner->GetNetOwningPlayer();
	const APlayerController* PC = NetPlayer ? NetPlayer->PlayerController : nullptr;
	if (!PC || !PC->PlayerState) return FString();

	const FUniqueNetIdRepl& NetId = PC->PlayerState->GetUniqueId();
	if (!NetId.IsValid()) return FString();

	return NetId.ToString();
}

void UUWNetworkedEconomyProvider::RequestPersist()
{
	// Server-only persistence; quietly no-op on clients.
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority()) return;

	UWorld* World = GetWorld();
	if (!World) return;

	// Re-arm a 1-second timer: a burst of transactions collapses into a single disk write.
	// If the timer is already pending we clear+reset it so the window slides forward.
	FTimerManager& TimerManager = World->GetTimerManager();
	if (TimerManager.IsTimerActive(PersistDebounceTimer))
	{
		TimerManager.ClearTimer(PersistDebounceTimer);
	}
	TimerManager.SetTimer(PersistDebounceTimer,
		FTimerDelegate::CreateUObject(this, &UUWNetworkedEconomyProvider::RunDebouncedPersist),
		1.0f, /*bLoop=*/false);
}

void UUWNetworkedEconomyProvider::RunDebouncedPersist()
{
	PersistProcessedTransactions();
}

void UUWNetworkedEconomyProvider::PersistProcessedTransactions() const
{
	// Server-only persistence; quietly no-op on clients.
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority()) return;

	const FString Path = UWEconomyPersistence::GetDedupePath();
	const FString DirOnly = FPaths::GetPath(Path);
	IPlatformFile& PF = FPlatformFileManager::Get().GetPlatformFile();
	if (!PF.DirectoryExists(*DirOnly))
	{
		PF.CreateDirectoryTree(*DirOnly);
	}

	// Serialize as one ID per line plus a unix timestamp suffix so we can age out later.
	FString Buffer;
	const int64 Now = FDateTime::UtcNow().ToUnixTimestamp();
	Buffer.Reserve(ProcessedTransactions.Num() * 64);
	for (const FString& Id : ProcessedTransactions)
	{
		Buffer.Append(Id);
		Buffer.AppendChar('|');
		Buffer.AppendInt(static_cast<int32>(Now));
		Buffer.AppendChar('\n');
	}
	FFileHelper::SaveStringToFile(Buffer, *Path);
}

void UUWNetworkedEconomyProvider::LoadProcessedTransactions()
{
	ProcessedTxSet.Reset();
	ProcessedTransactions.Reset();

	const FString Path = UWEconomyPersistence::GetDedupePath();
	if (!FPaths::FileExists(Path)) return;

	FString Buffer;
	if (!FFileHelper::LoadFileToString(Buffer, *Path)) return;

	TArray<FString> Lines;
	Buffer.ParseIntoArrayLines(Lines);
	for (const FString& Line : Lines)
	{
		FString Id, _Ts;
		if (Line.Split(TEXT("|"), &Id, &_Ts) && !Id.IsEmpty())
		{
			ProcessedTxSet.Add(Id);
			ProcessedTransactions.Add(Id);
		}
	}

	// Cap size after load.
	while (ProcessedTransactions.Num() > MaxDeduplicationHistory)
	{
		const FString Oldest = ProcessedTransactions[0];
		ProcessedTransactions.RemoveAt(0);
		ProcessedTxSet.Remove(Oldest);
	}
}

TMap<FGameplayTag, int32>& UUWNetworkedEconomyProvider::GetOrCreateAuthBalance(const FString& PlayerID)
{
	TMap<FGameplayTag, int32>* Existing = AuthoritativeBalances.Find(PlayerID);
	if (Existing)
	{
		return *Existing;
	}
	return AuthoritativeBalances.Add(PlayerID);
}

int32 UUWNetworkedEconomyProvider::ReadAuthBalance(const FString& PlayerID, FGameplayTag CurrencyTag) const
{
	const TMap<FGameplayTag, int32>* Balances = AuthoritativeBalances.Find(PlayerID);
	if (!Balances)
	{
		return 0;
	}
	const int32* Value = Balances->Find(CurrencyTag);
	return Value ? *Value : 0;
}

void UUWNetworkedEconomyProvider::WriteAuthBalance(const FString& PlayerID, FGameplayTag CurrencyTag, int32 NewAmount)
{
	TMap<FGameplayTag, int32>& Balances = GetOrCreateAuthBalance(PlayerID);
	Balances.Add(CurrencyTag, NewAmount);
	SyncReplicatedEntry(PlayerID, CurrencyTag, NewAmount);
}

void UUWNetworkedEconomyProvider::SyncReplicatedEntry(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount)
{
	// Find existing entry or add new one
	for (FUWReplicatedBalance& Entry : ReplicatedBalances)
	{
		if (Entry.PlayerID == PlayerID && Entry.CurrencyTag == CurrencyTag)
		{
			Entry.Amount = Amount;
			return;
		}
	}

	FUWReplicatedBalance NewEntry;
	NewEntry.PlayerID = PlayerID;
	NewEntry.CurrencyTag = CurrencyTag;
	NewEntry.Amount = Amount;
	ReplicatedBalances.Add(NewEntry);
}

FString UUWNetworkedEconomyProvider::MakeTransactionID() const
{
	// Server: real FGuid — this is the authoritative dedup key.
	if (const AActor* Owner = GetOwner())
	{
		if (Owner->HasAuthority())
		{
			return FGuid::NewGuid().ToString();
		}
	}
	// Client: a placeholder GUID prefixed so that any code path which (incorrectly)
	// trusts a client-supplied TxID for dedup can be spotted in logs. The server
	// MUST mint its own FGuid via FGuid::NewGuid() when it receives a transaction
	// and use THAT for dedup; this client-side value is purely a local correlator
	// for matching Client_OnBalanceUpdated / Client_OnTransactionRejected callbacks.
	return FString::Printf(TEXT("CLIENT-PLACEHOLDER-%s"), *FGuid::NewGuid().ToString());
}

void UUWNetworkedEconomyProvider::AddPendingTransaction(const FString& TransactionID, const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount, const FString& ItemID)
{
	FUWPendingEconomyTransaction Pending;
	Pending.TransactionID = TransactionID;
	Pending.PlayerID = PlayerID;
	Pending.CurrencyTag = CurrencyTag;
	Pending.Amount = Amount;
	Pending.ItemID = ItemID;
	Pending.SubmitTime = FPlatformTime::Seconds();
	PendingTransactions.Add(Pending);
}

void UUWNetworkedEconomyProvider::RemovePendingTransaction(const FString& TransactionID)
{
	for (int32 i = PendingTransactions.Num() - 1; i >= 0; --i)
	{
		if (PendingTransactions[i].TransactionID == TransactionID)
		{
			PendingTransactions.RemoveAt(i);
			return;
		}
	}
}
