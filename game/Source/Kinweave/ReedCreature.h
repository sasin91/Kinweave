#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ReedCreature.generated.h"

class AReedForage;
class AReedJam;
class AReedPlayer;
class UAudioComponent;
class USoundWave;
class UStaticMeshComponent;

UCLASS()
class KINWEAVE_API AReedCreature : public AActor
{
    GENERATED_BODY()

public:
    AReedCreature();
    void Initialize(int32 InSlot);
    void SetCurrentSense(bool bInHasCurrentSense);
    FString React(const FString& Action, AActor* Ball, bool bHasInspected,
        AActor* InReturnTarget = nullptr, bool bInShallows = false, bool bAlreadySensedCurrent = false);
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UPROPERTY(ReplicatedUsing=OnRep_Slot, BlueprintReadOnly, Category="Companion")
    int32 Slot = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category="Companion")
    FString Reaction = TEXT("idle");

    UPROPERTY(Replicated, BlueprintReadOnly, Category="Companion")
    TObjectPtr<AActor> Target;

    UPROPERTY(Replicated, BlueprintReadOnly, Category="Companion")
    bool bHasCurrentSense = false;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Companion", meta=(ClampMin="0"))
    float ChaseSpeed = 620.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Companion", meta=(ClampMin="0"))
    float TapSlowSpeed = 450.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Companion", meta=(ClampMin="0"))
    float TapReach = 135.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Companion", meta=(ClampMin="0"))
    float CrouchDuration = 0.35f;

protected:
    virtual void BeginPlay() override;

private:
    UFUNCTION()
    void OnRep_Slot();

    void BuildShape();
    void ClearSpottedForage();
    void Move(float DeltaSeconds);
    void Pose(float DeltaSeconds);

    // Camp behaviour while nothing else holds the companion's attention. False leaves Move unchanged.
    bool MoveWithMusic(float DeltaSeconds);
    bool Invite(AReedJam* Jam, AReedPlayer* Friend, float DeltaSeconds);
    bool SettleNear(const AReedPlayer* Friend, float DeltaSeconds);
    bool StepTo(const FVector& Goal, float Speed, float DeltaSeconds);
    void FaceToward(const FVector& Point, float DeltaSeconds);
    void SetMusicReaction(const TCHAR* NewReaction, AActor* NewTarget = nullptr);
    bool IsMusical() const;
    void WhistlePending();

    UFUNCTION(NetMulticast, Reliable)
    void Whistle(const TArray<uint8>& Degrees, const TArray<uint8>& Delays);

    UPROPERTY()
    TObjectPtr<USceneComponent> Body;

    UPROPERTY()
    TObjectPtr<USceneComponent> SpineFront;

    UPROPERTY()
    TObjectPtr<USceneComponent> HeadPivot;

    UPROPERTY()
    TObjectPtr<USceneComponent> LeftEar;

    UPROPERTY()
    TObjectPtr<USceneComponent> RightEar;

    UPROPERTY()
    TObjectPtr<USceneComponent> FrontLeftLeg;

    UPROPERTY()
    TObjectPtr<USceneComponent> FrontRightLeg;

    UPROPERTY()
    TObjectPtr<USceneComponent> BackLeftLeg;

    UPROPERTY()
    TObjectPtr<USceneComponent> BackRightLeg;

    UPROPERTY()
    TArray<TObjectPtr<USceneComponent>> TailPivots;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> Plumes;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> SenseCrest;

    FVector Home = FVector::ZeroVector;
    FVector LastActorPos = FVector::ZeroVector;
    bool bHasLastPos = false;
    float SmoothedSpeed = 0.f;
    TWeakObjectPtr<AActor> ReturnTarget;
    TWeakObjectPtr<AReedForage> SpottedForage;
    float Remaining = 0.f;
    float CrouchRemaining = 0.f;
    float Phase = 0.f;
    float AnimClock = 0.f;
    bool bTappedThisChase = false;

    UPROPERTY()
    TArray<TObjectPtr<USoundWave>> WhistleSounds;

    UPROPERTY()
    TArray<TObjectPtr<UAudioComponent>> WhistleVoices;

    struct FWhistleNote
    {
        double At = 0;
        uint8 Degree = 0;
    };
    TArray<FWhistleNote> WhistleNotes;
    double WhistleStartedAt = 0;
    int32 WhistleVoice = 0;
    bool bSettled = false;
    bool bHasSettleSpot = false;
    FVector SettleSpot = FVector::ZeroVector;
    bool bInviting = false;
    double InviteEndsAt = 0;
    double NextInviteAt = 0;
    bool bWasDrumming = false;
};
