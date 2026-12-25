#include "ReedBridge.h"

#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "IWebSocket.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ReedBasket.h"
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
    PublishSaveStatus();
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
    PublishSaveStatus();
    UE_LOG(LogReedBridge, Display, TEXT("Reconnecting to %s in two seconds"), *Url);
    GetWorld()->GetTimerManager().SetTimer(Timer, this, &UReedBridge::Connect, 2.f);
}

void UReedBridge::BindBasket(AReedBasket* InBasket)
{
    Basket = InBasket;
    PublishSaveStatus();
}

void UReedBridge::PublishSaveStatus()
{
    if (Basket)
    {
        Basket->SetSaveStatus(bReady, bOffline, DeferredScorer != 0 ||
            Pending.ContainsByPredicate([](const FObservation& Play) { return Play.bBasket; }));
    }
}

bool UReedBridge::CanAdvanceBasket(int32 Slot) const
{
    return Basket && (Slot == 1 || Slot == 2) && Basket->GetStage() < EReedBasketStage::Woven &&
        (bOffline || (bReady && !Pending.ContainsByPredicate([Slot](const FObservation& Play)
        {
            return Play.Slot == Slot || Play.bBasket;
        })));
}

void UReedBridge::AdvanceBasket(int32 Slot)
{
    if (!CanAdvanceBasket(Slot)) return;
    const bool bGather = Basket->GetStage() == EReedBasketStage::Empty;
    if (bOffline)
    {
        Basket->SetStage(bGather ? EReedBasketStage::Gathered : EReedBasketStage::Woven);
        return;
    }
    Queue(Slot, bGather ? TEXT("gather") : TEXT("weave"));
}

void UReedBridge::RecordBasketScore(int32 Slot)
{
    if (!Basket || Basket->GetStage() != EReedBasketStage::Woven || (Slot != 1 && Slot != 2)) return;
    if (bOffline)
    {
        Basket->SetStage(EReedBasketStage::Scored);
        return;
    }
    if (Basket->IsSaving()) return;
    DeferredScorer = Slot;
    PublishSaveStatus();
    SendNext();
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

    Queue(Slot, Action, &Response);
}

void UReedBridge::Queue(int32 Slot, const FString& Action, const FString* CreatureResponse)
{
    // Retry this exact payload even if a reconnect snapshot has already advanced the sequence.
    FObservation& Play = Pending.Add_GetRef({Slot, Next[Slot - 1], {}, CreatureResponse == nullptr});
    auto Writer = TJsonWriterFactory<>::Create(&Play.Message);
    Writer->WriteObjectStart();
    Writer->WriteValue(TEXT("type"), TEXT("observe"));
    Writer->WriteValue(TEXT("sequence"), Play.Sequence);
    Writer->WriteObjectStart(TEXT("play"));
    Writer->WriteValue(TEXT("player"), Slot == 1 ? TEXT("p1") : TEXT("p2"));
    Writer->WriteValue(TEXT("action"), Action);
    if (CreatureResponse)
    {
        Writer->WriteValue(TEXT("creature"), Slot == 1 ? TEXT("pip") : TEXT("moss"));
        Writer->WriteValue(TEXT("response"), *CreatureResponse);
    }
    Writer->WriteObjectEnd();
    Writer->WriteObjectEnd();
    Writer->Close();
    PublishSaveStatus();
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
    // Allocate the next sequence only after the previous observation has settled.
    if (DeferredScorer && Pending.IsEmpty())
    {
        const int32 Slot = DeferredScorer;
        DeferredScorer = 0;
        if (Basket->GetStage() == EReedBasketStage::Woven)
        {
            Queue(Slot, TEXT("score"));
            return;
        }
    }
    PublishSaveStatus();
    if (Pending.IsEmpty()) return;
    bInFlight = true;
    ++Pending[0].Attempts;
    GetWorld()->GetTimerManager().SetTimer(Timer, this, &UReedBridge::Retry, 5.f);
    Socket->Send(Pending[0].Message);
}

void UReedBridge::Sync()
{
    bReady = false;
    PublishSaveStatus();
    Socket->Send(TEXT("{\"type\":\"sync\"}"));
    GetWorld()->GetTimerManager().SetTimer(Timer, this, &UReedBridge::Retry, 5.f);
}

bool UReedBridge::ReadBasket(const FJsonObject& State)
{
    FString Stage;
    if (!Basket || !State.TryGetStringField(TEXT("basket"), Stage)) return false;
    if (Stage == TEXT("empty")) Basket->SetStage(EReedBasketStage::Empty);
    else if (Stage == TEXT("gathered")) Basket->SetStage(EReedBasketStage::Gathered);
    else if (Stage == TEXT("woven")) Basket->SetStage(EReedBasketStage::Woven);
    else if (Stage == TEXT("scored")) Basket->SetStage(EReedBasketStage::Scored);
    else return false;
    return true;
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
    return bFoundPip && bFoundMoss && ReadBasket(**State);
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
        FString Response;
        if (!(*Play)->TryGetStringField(TEXT("response"), Response))
        {
            const TSharedPtr<FJsonObject>* Event;
            if (!Frame->TryGetObjectField(TEXT("event"), Event) || !ReadBasket(**Event)) return Sync();
        }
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
