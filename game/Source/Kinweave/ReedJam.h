#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ReedInstrument.h"
#include "ReedJam.generated.h"

class UPointLightComponent;
class USceneComponent;

// The campfire. Owns the camp's shared morale for this session. Nothing here reaches Rust.
UCLASS()
class KINWEAVE_API AReedJam : public AActor
{
    GENERATED_BODY()

public:
    AReedJam();
    static AReedJam* Get(UWorld* World);
    static const FVector FireLocation;

    float GetMorale() const { return Morale; }
    // Vigor regeneration, from 1.0 to 1.15 whoever and however many are playing.
    float VigorScale() const { return 1.f + 0.15f * Morale; }

    // Server record of accepted notes.
    void NoteStarted(EReedInstrumentKind Kind, uint8 Degree, const FVector& At);
    void NoteHeld(const FVector& At);
    void NoteEnded();
    bool IsMusicAtFire() const;
    // False until someone plays, and again once the camp has settled.
    bool IsStirring() const;
    // Hands the last phrase to one answering companion. Delays precede each note in hundredths of a second.
    bool TakePhrase(const FVector& Listener, TArray<uint8>& Degrees, TArray<uint8>& Delays);

    // Each peer follows the notes it hears.
    void HearNote(EReedInstrumentKind Kind);
    double GetLastHeardAt() const { return LastHeardAt; }
    // 1 on a beat, falling to 0. Carries on briefly at the last tempo.
    float GetBeat(int32& OutBeat) const;

    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
    virtual void BeginPlay() override;

private:
    struct FPhraseNote
    {
        double At = 0;
        uint8 Degree = 0;
        bool bFlute = false;
    };

    UFUNCTION()
    void OnRep_Morale(float Previous);

    bool HasCompany() const;

    UPROPERTY(ReplicatedUsing = OnRep_Morale)
    float Morale = 0.f;

    TArray<FPhraseNote> Phrase;
    FVector PhraseAt = FVector::ZeroVector;
    bool bPhraseWaiting = false;
    double LastSoundAt = -1000;
    double LastFireMusicAt = -1000;

    double LastHeardAt = -1000;
    double LastBeatAt = -1000;
    double LastDrumAt = -1000;
    double BeatEvery = 0;
    int32 Beats = 0;

    UPROPERTY()
    TArray<TObjectPtr<USceneComponent>> Flames;

    UPROPERTY()
    TObjectPtr<UPointLightComponent> FireLight;
};
