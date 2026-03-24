// Copyright NALWorlds Team. All Rights Reserved.

#include "Economy/UWNetworkedEconomyProvider.h"
#include "Net/UnrealNetwork.h"

UUWNetworkedEconomyProvider::UUWNetworkedEconomyProvider()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWNetworkedEconomyProvider::BeginPlay()
{
	Super::BeginPlay();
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

	// Server path: apply immediately
	if (Owner->HasAuthority())
	{
		FString TxID = MakeTransactionID();
		Server_AddCurrency(TxID, PlayerID, CurrencyTag, Amount);
		return true;
	}

	// Client path: send RPC
	FString TxID = MakeTransactionID();
	AddPendingTransaction(TxID, PlayerID, CurrencyTag, Amount);
	Server_AddCurrency(TxID, PlayerID, CurrencyTag, Amount);
	return true; // Optimistic — confirmation comes via multicast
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

	if (Owner->HasAuthority())
	{
		FString TxID = MakeTransactionID();
		Server_RemoveCurrency(TxID, PlayerID, CurrencyTag, Amount);
		return true;
	}

	FString TxID = MakeTransactionID();
	AddPendingTransaction(TxID, PlayerID, CurrencyTag, -Amount);
	Server_RemoveCurrency(TxID, PlayerID, CurrencyTag, Amount);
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

	// If we are the server, process inline
	if (Owner->HasAuthority())
	{
		FString TxID = MakeTransactionID();
		Server_PurchaseItem(TxID, PlayerID, ItemID, CurrencyTag);
		// The server RPC handler will multicast the result
		return EUWPurchaseResult::Success; // Server will validate
	}

	// Client: send RPC, return optimistic success (real result arrives via multicast)
	FString TxID = MakeTransactionID();
	AddPendingTransaction(TxID, PlayerID, FGameplayTag(), 0, ItemID);
	Server_PurchaseItem(TxID, PlayerID, ItemID, CurrencyTag);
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

	FString TxID = MakeTransactionID();

	if (Owner->HasAuthority())
	{
		Server_TransferCurrency(TxID, FromPlayerID, ToPlayerID, CurrencyTag, Amount);
		return true;
	}

	AddPendingTransaction(TxID, FromPlayerID, CurrencyTag, -Amount);
	Server_TransferCurrency(TxID, FromPlayerID, ToPlayerID, CurrencyTag, Amount);
	return true;
}

// ---------------------------------------------------------------------------
// Server RPCs
// ---------------------------------------------------------------------------

void UUWNetworkedEconomyProvider::Server_AddCurrency_Implementation(const FString& TransactionID, const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount)
{
	if (Amount <= 0 || !CurrencyTag.IsValid())
	{
		return;
	}

	if (IsTransactionProcessed(TransactionID))
	{
		return;
	}
	MarkTransactionProcessed(TransactionID);

	TMap<FGameplayTag, int32>& Balances = GetOrCreateAuthBalance(PlayerID);
	int32& Current = Balances.FindOrAdd(CurrencyTag, 0);

	int32 NewAmount = Current + Amount;

	// Enforce cap
	if (const int32* Cap = CurrencyCaps.Find(CurrencyTag))
	{
		if (*Cap > 0 && NewAmount > *Cap)
		{
			NewAmount = *Cap;
		}
	}

	int32 Delta = NewAmount - Current;
	if (Delta <= 0)
	{
		return;
	}

	Current = NewAmount;

	// Sync replicated state
	SyncReplicatedEntry(PlayerID, CurrencyTag, NewAmount);

	// Multicast to all clients
	Client_OnBalanceUpdated(PlayerID, CurrencyTag, NewAmount, Delta);
}

void UUWNetworkedEconomyProvider::Server_RemoveCurrency_Implementation(const FString& TransactionID, const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount)
{
	if (Amount <= 0 || !CurrencyTag.IsValid())
	{
		return;
	}

	if (IsTransactionProcessed(TransactionID))
	{
		return;
	}
	MarkTransactionProcessed(TransactionID);

	TMap<FGameplayTag, int32>* Balances = AuthoritativeBalances.Find(PlayerID);
	if (!Balances)
	{
		return;
	}

	int32* Current = Balances->Find(CurrencyTag);
	if (!Current || *Current < Amount)
	{
		return;
	}

	*Current -= Amount;

	SyncReplicatedEntry(PlayerID, CurrencyTag, *Current);
	Client_OnBalanceUpdated(PlayerID, CurrencyTag, *Current, -Amount);
}

void UUWNetworkedEconomyProvider::Server_PurchaseItem_Implementation(const FString& TransactionID, const FString& PlayerID, const FString& ItemID, FGameplayTag CurrencyTag)
{
	if (IsTransactionProcessed(TransactionID))
	{
		Client_OnPurchaseResult(TransactionID, EUWPurchaseResult::ServerError);
		return;
	}
	MarkTransactionProcessed(TransactionID);

	// Look up item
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

	int32 Price = ItemInfo->Value;

	// Check balance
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

	// Deduct
	*Current -= Price;

	SyncReplicatedEntry(PlayerID, ActualCurrency, *Current);
	Client_OnBalanceUpdated(PlayerID, ActualCurrency, *Current, -Price);
	Client_OnPurchaseResult(TransactionID, EUWPurchaseResult::Success);
}

void UUWNetworkedEconomyProvider::Server_TransferCurrency_Implementation(const FString& TransactionID, const FString& FromPlayerID, const FString& ToPlayerID, FGameplayTag CurrencyTag, int32 Amount)
{
	if (Amount <= 0 || !CurrencyTag.IsValid() || FromPlayerID == ToPlayerID)
	{
		return;
	}

	if (IsTransactionProcessed(TransactionID))
	{
		return;
	}
	MarkTransactionProcessed(TransactionID);

	// Validate sender balance
	TMap<FGameplayTag, int32>* SenderBalances = AuthoritativeBalances.Find(FromPlayerID);
	if (!SenderBalances)
	{
		return;
	}

	int32* SenderCurrent = SenderBalances->Find(CurrencyTag);
	if (!SenderCurrent || *SenderCurrent < Amount)
	{
		return;
	}

	// Deduct from sender
	*SenderCurrent -= Amount;
	SyncReplicatedEntry(FromPlayerID, CurrencyTag, *SenderCurrent);
	Client_OnBalanceUpdated(FromPlayerID, CurrencyTag, *SenderCurrent, -Amount);

	// Credit receiver
	TMap<FGameplayTag, int32>& ReceiverBalances = GetOrCreateAuthBalance(ToPlayerID);
	int32& ReceiverCurrent = ReceiverBalances.FindOrAdd(CurrencyTag, 0);

	int32 NewReceiverAmount = ReceiverCurrent + Amount;

	// Enforce cap on receiver
	if (const int32* Cap = CurrencyCaps.Find(CurrencyTag))
	{
		if (*Cap > 0 && NewReceiverAmount > *Cap)
		{
			NewReceiverAmount = *Cap;
		}
	}

	int32 ReceiverDelta = NewReceiverAmount - ReceiverCurrent;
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
	return ProcessedTransactions.Contains(TransactionID);
}

void UUWNetworkedEconomyProvider::MarkTransactionProcessed(const FString& TransactionID)
{
	ProcessedTransactions.Add(TransactionID);

	// Trim oldest entries if we exceed the limit
	while (ProcessedTransactions.Num() > MaxDeduplicationHistory)
	{
		ProcessedTransactions.RemoveAt(0);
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

FString UUWNetworkedEconomyProvider::MakeTransactionID()
{
	return FGuid::NewGuid().ToString();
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
