#include "ReedBridge.h"

#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "IWebSocket.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ReedGameMode.h"
#include "Serialization/JsonSerializer.h"
#include "TimerManager.h"
#include "WebSocketsModule.h"

DEFINE_LOG_CATEGORY_STATIC(LogReedBridge, Log, All);

void UReedBridge::BeginPlay()
{
    Super::BeginPlay();
    if (GetWorld()->GetNetMode() == NM_Client) return;

    bOffline = FParse::Param(FCommandLine::Get(), TEXT("KinweaveOffline"));
    if (bOffline) return;

    int32 Port = 8787;
    FParse::Value(FCommandLine::Get(), TEXT("KinweavePort="), Port);
    Url = FString::Printf(TEXT("ws://127.0.0.1:%d/api/clearing"), Port);
    Connect();
}

void UReedBridge::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetWorld()->GetTimerManager().ClearTimer(Timer);
    Disconnect();
    Super::EndPlay(EndPlayReason);
}

void UReedBridge::Connect()
{
    TMap<FString, FString> Headers;
    Headers.Add(TEXT("X-Kinweave-Server"), TEXT("reedwake"));
    Socket = FWebSocketsModule::Get().CreateWebSocket(Url, FString(), Headers);
    Socket->SetTextMessageMemoryLimit(4096);
    Socket->OnMessage().AddUObject(this, &UReedBridge::Receive);
    Socket->OnConnectionError().AddWeakLambda(this, [this](const FString&) { Retry(); });
    Socket->OnClosed().AddWeakLambda(this, [this](int32, const FString&, bool) { Retry(); });
    GetWorld()->GetTimerManager().SetTimer(Timer, this, &UReedBridge::Retry, 5.f);
    Socket->Connect();
}

void UReedBridge::Disconnect()
{
    bReady = false;
    bInFlight = false;
    AwaitRevision = 0;
    if (!Socket) return;

    Socket->OnMessage().RemoveAll(this);
    Socket->OnConnectionError().RemoveAll(this);
    Socket->OnClosed().RemoveAll(this);
    Socket->Close();
    Socket.Reset();
}

void UReedBridge::Retry()
{
    Disconnect();
    UE_LOG(LogReedBridge, Display, TEXT("Reconnecting to %s in two seconds"), *Url);
    GetWorld()->GetTimerManager().SetTimer(Timer, this, &UReedBridge::Connect, 2.f);
}

void UReedBridge::Observe(int32 Slot, const FString& Action, const FString& Response)
{
    if (Slot != 1 && Slot != 2) return;
    if (bOffline)
    {
        if (Slot == 2 && Action == TEXT("retrieve") && Response == TEXT("inspect")) bInspected = true;
        if (Response == TEXT("sense_current")) bSensedCurrent[Slot - 1] = true;
        return;
    }
    if (!bReady || Pending.ContainsByPredicate([Slot](const FObservation& Play) { return Play.Slot == Slot; }))
    {
        UE_LOG(LogReedBridge, Warning, TEXT("Skipped unsaved observation for p%d"), Slot);
        return;
    }

    // Retry this exact payload even if a reconnect snapshot has already advanced the sequence.
    FObservation& Play = Pending.Add_GetRef({Slot, Next[Slot - 1], {}});
    auto Writer = TJsonWriterFactory<>::Create(&Play.Message);
    Writer->WriteObjectStart();
    Writer->WriteValue(TEXT("type"), TEXT("observe"));
    Writer->WriteValue(TEXT("sequence"), Play.Sequence);
    Writer->WriteObjectStart(TEXT("play"));
    Writer->WriteValue(TEXT("player"), Slot == 1 ? TEXT("p1") : TEXT("p2"));
    Writer->WriteValue(TEXT("creature"), Slot == 1 ? TEXT("pip") : TEXT("moss"));
    Writer->WriteValue(TEXT("action"), Action);
    Writer->WriteValue(TEXT("response"), Response);
    Writer->WriteObjectEnd();
    Writer->WriteObjectEnd();
    Writer->Close();
    SendNext();
}

void UReedBridge::SendNext()
{
    if (!bReady) return;
    // A receipt can arrive before the event which advances this player's sequence.
    if (bInFlight)
    {
        if (AwaitRevision == 0 || Revision < AwaitRevision) return;
        Pending.RemoveAt(0);
        bInFlight = false;
        AwaitRevision = 0;
    }
    GetWorld()->GetTimerManager().ClearTimer(Timer);
    if (!Pending.IsEmpty() && Pending[0].Attempts >= 3)
    {
        UE_LOG(LogReedBridge, Warning, TEXT("Retry limit reached for p%d, using the latest snapshot"), Pending[0].Slot);
        Pending.RemoveAt(0);
    }
    if (Pending.IsEmpty()) return;
    bInFlight = true;
    ++Pending[0].Attempts;
    GetWorld()->GetTimerManager().SetTimer(Timer, this, &UReedBridge::Retry, 5.f);
    Socket->Send(Pending[0].Message);
}

void UReedBridge::Sync()
{
    bReady = false;
    Socket->Send(TEXT("{\"type\":\"sync\"}"));
    GetWorld()->GetTimerManager().SetTimer(Timer, this, &UReedBridge::Retry, 5.f);
}

bool UReedBridge::ReadSnapshot(const FJsonObject& Frame)
{
    const TSharedPtr<FJsonObject>* State;
    const TSharedPtr<FJsonObject>* Counters;
    const TArray<TSharedPtr<FJsonValue>>* Creatures;
    if (Frame.GetStringField(TEXT("region")) != TEXT("reedwake")
        || !Frame.TryGetNumberField(TEXT("revision"), Revision)
        || !Frame.TryGetObjectField(TEXT("next"), Counters)
        || !(*Counters)->TryGetNumberField(TEXT("p1"), Next[0])
        || !(*Counters)->TryGetNumberField(TEXT("p2"), Next[1])
        || !Frame.TryGetObjectField(TEXT("state"), State)
        || !(*State)->TryGetArrayField(TEXT("creatures"), Creatures)) return false;

    bool bFoundPip = false;
    bool bFoundMoss = false;
    for (const auto& Value : *Creatures)
    {
        const TSharedPtr<FJsonObject>* Creature;
        if (!Value->TryGetObject(Creature)) continue;
        const FString Id = (*Creature)->GetStringField(TEXT("id"));
        if (Id != TEXT("pip") && Id != TEXT("moss")) continue;
        TArray<FString> Memories;
        if (!(*Creature)->TryGetStringArrayField(TEXT("memories"), Memories)) return false;
        if (Id == TEXT("pip"))
        {
            bSensedCurrent[0] = Memories.Contains(TEXT("sense_current"));
            bFoundPip = true;
        }
        else
        {
            bInspected = Memories.Contains(TEXT("inspect"));
            bSensedCurrent[1] = Memories.Contains(TEXT("sense_current"));
            bFoundMoss = true;
        }
    }
    return bFoundPip && bFoundMoss;
}

void UReedBridge::Receive(const FString& Message)
{
    TSharedPtr<FJsonObject> Frame;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Message), Frame,
            FJsonSerializer::EFlags::StoreNumbersAsStrings) || !Frame) return Retry();

    const FString Type = Frame->GetStringField(TEXT("type"));
    uint64 Incoming;
    if (Type == TEXT("snapshot"))
    {
        if (!ReadSnapshot(*Frame)) return Retry();
        bReady = true;
        if (AReedGameMode* Mode = Cast<AReedGameMode>(GetOwner()))
        {
            Mode->SyncCreatureMemories();
        }
        UE_LOG(LogReedBridge, Display, TEXT("Reedwake ready at revision %llu"), Revision);
    }
    else if (Type == TEXT("event"))
    {
        if (!bReady) return;
        if (!Frame->TryGetNumberField(TEXT("revision"), Incoming) || Incoming != Revision + 1) return Sync();
        const TSharedPtr<FJsonObject>* Play;
        if (!Frame->TryGetObjectField(TEXT("play"), Play)) return Sync();
        const FString Player = (*Play)->GetStringField(TEXT("player"));
        if (Player != TEXT("p1") && Player != TEXT("p2")) return Sync();
        ++Next[Player == TEXT("p1") ? 0 : 1];
        Revision = Incoming;
        const FString Response = (*Play)->GetStringField(TEXT("response"));
        if (Player == TEXT("p2") && Response == TEXT("inspect"))
            bInspected = true;
        if (Response == TEXT("sense_current"))
        {
            bSensedCurrent[Player == TEXT("p1") ? 0 : 1] = true;
            if (AReedGameMode* Mode = Cast<AReedGameMode>(GetOwner()))
            {
                Mode->SyncCreatureMemories();
            }
        }
    }
    else if (Type == TEXT("ack") && bInFlight)
    {
        const FObservation& Play = Pending[0];
        if (!Frame->TryGetNumberField(TEXT("sequence"), Incoming) || Incoming != Play.Sequence
            || Frame->GetStringField(TEXT("player")) != (Play.Slot == 1 ? TEXT("p1") : TEXT("p2"))
            || !Frame->TryGetNumberField(TEXT("revision"), AwaitRevision)) return Retry();
    }
    else if (Type == TEXT("error") && bInFlight)
    {
        const FString Code = Frame->GetStringField(TEXT("code"));
        if (Code == TEXT("busy") || Code == TEXT("unavailable")) return Retry();
        UE_LOG(LogReedBridge, Warning, TEXT("Observation rejected: %s"), *Code);
        Pending.RemoveAt(0);
        bInFlight = false;
        return Sync();
    }
    else return Retry();

    SendNext();
}
