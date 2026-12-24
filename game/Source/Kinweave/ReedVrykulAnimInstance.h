#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "ReedVrykulAnimInstance.generated.h"

class UAnimSequence;

struct FReedVrykulAnimState
{
    // Mesh space, from the same gait that keeps the feet planted. Left first.
    FVector Soles[2] = { FVector::ZeroVector, FVector::ZeroVector };
    float FootPitch[2] = { 0.f, 0.f };
    // Swing of each hanging arm, then the elbow. Pitch is forward and yaw is right.
    FRotator Arms[2] = { FRotator::ZeroRotator, FRotator::ZeroRotator };
    float Elbows[2] = { 0.f, 0.f };
    FRotator Chest = FRotator::ZeroRotator;
    // Wrists on an instrument, in mesh space.
    bool bPlaying = false;
    FVector Hands[2] = { FVector::ZeroVector, FVector::ZeroVector };
    float PlayAlpha = 0.f;
    bool bMounted = false;
    bool bFastGlide = false;
    bool bCarryingBall = false;
    bool bBallLowOffer = false;
    bool bCarryingMat = false;
    bool bBlowingHorn = false;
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

    FReedVrykulAnimProxy Proxy;
    float AnimClock = 0.f;
    float PlayAlpha = 0.f;
    FVector LastHands[2] = { FVector::ZeroVector, FVector::ZeroVector };
};
