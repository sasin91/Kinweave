#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ReedInstrument.generated.h"

class APawn;
class AReedPlayer;
class UAudioComponent;
class USoundWave;

UENUM()
enum class EReedInstrumentKind : uint8
{
    Drum,
    Flute
};

// A drum or flute carried like a rush mat. Its player hears a note at once, everyone else through the server.
UCLASS()
class KINWEAVE_API AReedInstrument : public AActor
{
    GENERATED_BODY()

public:
    AReedInstrument();
    void Initialize(EReedInstrumentKind InKind) { Kind = InKind; }

    static AReedInstrument* HeldBy(const APawn* Pawn);
    static AReedInstrument* FindLoose(const APawn* Pawn, double MaxDistance);
    // Semitones above the flute's low A for degrees 0 to 9.
    static int32 FluteSemitones(uint8 Degree);

    APawn* GetHolder() const;
    EReedInstrumentKind GetKind() const { return Kind; }

    bool TryPickUp(AReedPlayer* Player);
    bool TryPlace(APawn* Pawn);
    void DropIfHeldBy(APawn* Pawn);

    // Local input. A drum ignores the release, a flute sustains until it.
    void Press(bool bHigh, float LookPitch);
    void Release(bool bHigh);

    // 1 at a drum hit, falling to 0 as the hand comes back up.
    float GetStrike() const;
    bool WasLastNoteHigh() const { return bLastNoteHigh; }
    bool IsSounding() const { return bSounding; }

    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
    virtual void BeginPlay() override;

private:
    // Allows short bursts from network jitter without raising the sustained rate.
    struct FNoteRate
    {
        double Tokens = 0;
        double LastAt = -1000;
        bool Take(double Now, double Burst);
    };

    UFUNCTION(Server, Reliable)
    void ServerNoteOn(uint8 Degree);

    UFUNCTION(Server, Reliable)
    void ServerNoteOff();

    UFUNCTION(NetMulticast, Unreliable)
    void RelayNote(AReedPlayer* Player, uint8 Degree, uint8 Serial, bool bOn);

    void EndLocalNote();
    void EndServerNote();
    void SoundNote(AReedPlayer* Player, uint8 Degree);
    void StopSounding();
    void SetDown(const FVector& From, const FVector& Wanted, float Yaw);

    UPROPERTY(Replicated)
    EReedInstrumentKind Kind = EReedInstrumentKind::Drum;

    UPROPERTY()
    TArray<TObjectPtr<USoundWave>> DrumSounds;

    UPROPERTY()
    TArray<TObjectPtr<USoundWave>> FluteSounds;

    UPROPERTY()
    TArray<TObjectPtr<UAudioComponent>> Voices;

    int32 Voice = 0;

    // What this peer is sounding.
    TWeakObjectPtr<AReedPlayer> SoundingPlayer;
    TWeakObjectPtr<APawn> LastHolder;
    bool bSounding = false;
    bool bLastNoteHigh = false;
    double LastNoteAt = -1000;

    // The local player's own note.
    FNoteRate LocalRate;
    bool bLocalNote = false;
    bool bLocalHigh = false;
    bool bLocalAppActive = false;
    double LocalNoteAt = 0;

    // A partner's note as last relayed.
    uint8 RemoteSerial = 0;
    double RemoteExpiresAt = 0;

    // Server record of the accepted note.
    FNoteRate ServerRate;
    TWeakObjectPtr<AReedPlayer> ServerPlayer;
    uint8 ServerSerial = 0;
    uint8 ServerDegree = 0;
    bool bServerNote = false;
    double ServerNoteAt = 0;
    double NextRefreshAt = 0;
};
