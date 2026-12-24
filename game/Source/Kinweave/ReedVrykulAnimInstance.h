#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "ReedVrykulAnimInstance.generated.h"

class UAnimSequence;

struct FReedVrykulAnimState
{
    float GroundSpeed = 0.f;
    bool bSprinting = false;
    bool bFalling = false;
    bool bMounted = false;
    bool bFastGlide = false;
    bool bCarryingBall = false;
    bool bBallLowOffer = false;
    bool bCarryingMat = false;
    bool bBlowingHorn = false;
    uint8 ActionAnimKind = 0; // 0=None, 1=Throw, 2=Kick, 3=Interact
    float ActionAlpha = 0.f;
    float HeadYaw = 0.f;
    float CarryBob = 0.f;
    float AnimTime = 0.f;
};

struct FReedVrykulAnimProxy : public FAnimInstanceProxy
{
    FReedVrykulAnimProxy() = default;
    explicit FReedVrykulAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

    FReedVrykulAnimState State;
    TObjectPtr<UAnimSequence> IdleSeq = nullptr;
    TObjectPtr<UAnimSequence> WalkSeq = nullptr;
    TObjectPtr<UAnimSequence> JogSeq = nullptr;
    TObjectPtr<UAnimSequence> FallSeq = nullptr;

    virtual bool Evaluate(FPoseContext& Output) override;
};

UCLASS(Transient)
class KINWEAVE_API UReedVrykulAnimInstance : public UAnimInstance
{
    GENERATED_BODY()

public:
    UReedVrykulAnimInstance();

    virtual void NativeInitializeAnimation() override;
    virtual void NativeUpdateAnimation(float DeltaSeconds) override;

protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override {}

private:
    void EnsureSequences();

    UPROPERTY(Transient)
    TObjectPtr<UAnimSequence> IdleSeq;

    UPROPERTY(Transient)
    TObjectPtr<UAnimSequence> WalkSeq;

    UPROPERTY(Transient)
    TObjectPtr<UAnimSequence> JogSeq;

    UPROPERTY(Transient)
    TObjectPtr<UAnimSequence> FallSeq;

    FReedVrykulAnimProxy Proxy;
    float AnimClock = 0.f;
};
