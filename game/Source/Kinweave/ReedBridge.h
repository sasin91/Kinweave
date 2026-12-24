#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "ReedBridge.generated.h"

class AReedBasket;
class FJsonObject;
class IWebSocket;

// Owned by the authoritative GameMode. Physics never waits for a receipt.
UCLASS()
class KINWEAVE_API UReedBridge : public UActorComponent
{
    GENERATED_BODY()

public:
    bool HasInspected() const { return bInspected; }
    bool HasSensedCurrent(int32 Slot) const { return (Slot == 1 || Slot == 2) ? bSensedCurrent[Slot - 1] : false; }
    bool IsReady() const { return bReady; }
    void BindBasket(AReedBasket* InBasket);
    bool CanAdvanceBasket(int32 Slot) const;
    void AdvanceBasket(int32 Slot);
    void RecordBasketScore(int32 Slot);
    void Observe(int32 Slot, const FString& Action, const FString& Response);

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    struct FObservation
    {
        int32 Slot;
        uint64 Sequence;
        FString Message;
        bool bBasket;
        int32 Attempts = 0;
    };

    void Queue(int32 Slot, const FString& Action, const FString* CreatureResponse = nullptr);
    void PublishSaveStatus();
    bool ReadBasket(const FJsonObject& State);
    void Connect();
    void Disconnect();
    void Retry();
    void SendNext();
    void Sync();
    void Receive(const FString& Message);
    bool ReadSnapshot(const FJsonObject& Frame);

    UPROPERTY()
    TObjectPtr<AReedBasket> Basket;

    FString Url;
    TSharedPtr<IWebSocket> Socket;
    FTimerHandle Timer;
    TArray<FObservation> Pending;
    uint64 Next[2] = {};
    uint64 Revision = 0;
    uint64 AwaitRevision = 0;
    // A made shot can arrive while its throw is still awaiting a receipt.
    int32 DeferredScorer = 0;
    bool bInFlight = false;
    bool bReady = false;
    bool bInspected = false;
    bool bSensedCurrent[2] = {false, false};
    bool bOffline = false;
};
