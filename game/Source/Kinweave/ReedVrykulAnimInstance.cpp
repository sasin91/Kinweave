#include "ReedVrykulAnimInstance.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimNodeBase.h"
#include "BoneContainer.h"
#include "BonePose.h"
#include "ReedPlayer.h"

namespace
{
// Proven component-space axes for UE5 SKM_Manny / SKM_Quinn (with mesh rotated -90 deg Yaw):
//   CharLeft = +X_mesh, CharForward = +Y_mesh, CharUp = +Z_mesh.
//   +Angle around +X_mesh swings hanging limbs forward toward +Y_mesh (CharForward).
//   -Angle around +X_mesh bends knees backward toward -Y_mesh.
//   +Angle around +Z_mesh turns facing right (toward -X_mesh).
void ApplyCSDelta(FCSPose<FCompactPose>& CSPose, const FBoneContainer& BoneContainer,
    FName BoneName, const FVector& Axis, float AngleDeg)
{
    if (FMath::IsNearlyZero(AngleDeg, 0.05f)) return;
    const int32 RawIdx = BoneContainer.GetPoseBoneIndexForBoneName(BoneName);
    if (RawIdx == INDEX_NONE) return;
    const FCompactPoseBoneIndex CompactIdx = BoneContainer.MakeCompactPoseIndex(FMeshPoseBoneIndex(RawIdx));
    if (!CompactIdx.IsValid()) return;

    FTransform BoneCS = CSPose.GetComponentSpaceTransform(CompactIdx);
    const FQuat Delta(Axis.GetSafeNormal(), FMath::DegreesToRadians(AngleDeg));
    BoneCS.SetRotation((Delta * BoneCS.GetRotation()).GetNormalized());
    CSPose.SetComponentSpaceTransform(CompactIdx, BoneCS);
}
}

UReedVrykulAnimInstance::UReedVrykulAnimInstance()
{
}

void UReedVrykulAnimInstance::EnsureSequences()
{
    if (!IdleSeq)
    {
        IdleSeq = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
    }
    if (!WalkSeq)
    {
        WalkSeq = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd.MF_Unarmed_Walk_Fwd"));
    }
    if (!JogSeq)
    {
        JogSeq = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd.MF_Unarmed_Jog_Fwd"));
    }
    if (!FallSeq)
    {
        FallSeq = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Fall_Loop.MM_Fall_Loop"));
    }
    Proxy.IdleSeq = IdleSeq;
    Proxy.WalkSeq = WalkSeq;
    Proxy.JogSeq = JogSeq;
    Proxy.FallSeq = FallSeq;
}

void UReedVrykulAnimInstance::NativeInitializeAnimation()
{
    Super::NativeInitializeAnimation();
    EnsureSequences();
}

FAnimInstanceProxy* UReedVrykulAnimInstance::CreateAnimInstanceProxy()
{
    Proxy = FReedVrykulAnimProxy(this);
    EnsureSequences();
    return &Proxy;
}

void UReedVrykulAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);
    EnsureSequences();

    FReedVrykulAnimState State;
    if (const AReedPlayer* Player = Cast<AReedPlayer>(TryGetPawnOwner()))
    {
        State = Player->GetVrykulAnimState();
    }
    const float Rate = (State.bSprinting && !State.bMounted && !State.bFalling) ? 1.25f : 1.0f;
    AnimClock += DeltaSeconds * Rate;
    State.AnimTime = AnimClock;
    Proxy.State = State;
}

bool FReedVrykulAnimProxy::Evaluate(FPoseContext& Output)
{
    const FBoneContainer& BoneContainer = Output.Pose.GetBoneContainer();
    UAnimSequence* ActiveSeq = IdleSeq;
    if (!State.bMounted)
    {
        if (State.bFalling && FallSeq) ActiveSeq = FallSeq;
        else if (State.GroundSpeed > 340.f && JogSeq) ActiveSeq = JogSeq;
        else if (State.GroundSpeed > 18.f && WalkSeq) ActiveSeq = WalkSeq;
    }

    if (ActiveSeq)
    {
        const float Len = FMath::Max(0.01f, ActiveSeq->GetPlayLength());
        const float EvalTime = FMath::Fmod(FMath::Max(0.f, State.AnimTime), Len);
        FAnimationPoseData PoseData(Output);
        ActiveSeq->GetAnimationPose(PoseData, FAnimExtractContext(static_cast<double>(EvalTime), true));
    }
    else
    {
        Output.ResetToRefPose();
    }

    FCSPose<FCompactPose> CSPose;
    CSPose.InitPose(Output.Pose);

    const FVector AxisFwdTilt(1.f, 0.f, 0.f); // +X_mesh: +angle swings limb/torso forward toward +Y_mesh
    const FVector AxisSideRoll(0.f, 1.f, 0.f); // +Y_mesh: roll/splay around forward axis
    const FVector AxisYaw(0.f, 0.f, 1.f); // +Z_mesh: yaw around vertical axis

    // Subtle head look tracking (+ slight tilt upward when blowing the horn).
    ApplyCSDelta(CSPose, BoneContainer, TEXT("head"), AxisYaw, State.HeadYaw);
    if (State.bBlowingHorn)
    {
        ApplyCSDelta(CSPose, BoneContainer, TEXT("head"), AxisFwdTilt, -10.f);
    }

    if (State.bMounted)
    {
        const float Lean = State.bFastGlide ? 20.f : 12.f;
        ApplyCSDelta(CSPose, BoneContainer, TEXT("spine_02"), AxisFwdTilt, Lean * 0.5f);
        ApplyCSDelta(CSPose, BoneContainer, TEXT("spine_03"), AxisFwdTilt, Lean * 0.6f);

        // Seated astride the wyrm saddle gripping the neck reins.
        ApplyCSDelta(CSPose, BoneContainer, TEXT("thigh_l"), AxisFwdTilt, 54.f);
        ApplyCSDelta(CSPose, BoneContainer, TEXT("thigh_l"), AxisSideRoll, -30.f);
        ApplyCSDelta(CSPose, BoneContainer, TEXT("calf_l"), AxisFwdTilt, -58.f);

        ApplyCSDelta(CSPose, BoneContainer, TEXT("thigh_r"), AxisFwdTilt, 54.f);
        ApplyCSDelta(CSPose, BoneContainer, TEXT("thigh_r"), AxisSideRoll, 30.f);
        ApplyCSDelta(CSPose, BoneContainer, TEXT("calf_r"), AxisFwdTilt, -58.f);

        ApplyCSDelta(CSPose, BoneContainer, TEXT("upperarm_l"), AxisFwdTilt, 48.f);
        ApplyCSDelta(CSPose, BoneContainer, TEXT("lowerarm_l"), AxisFwdTilt, 28.f);
        ApplyCSDelta(CSPose, BoneContainer, TEXT("upperarm_r"), AxisFwdTilt, 48.f);
        ApplyCSDelta(CSPose, BoneContainer, TEXT("lowerarm_r"), AxisFwdTilt, 28.f);
    }
    else
    {
        if (State.bBlowingHorn)
        {
            ApplyCSDelta(CSPose, BoneContainer, TEXT("upperarm_r"), AxisFwdTilt, 78.f);
            ApplyCSDelta(CSPose, BoneContainer, TEXT("upperarm_r"), AxisYaw, -18.f);
            ApplyCSDelta(CSPose, BoneContainer, TEXT("lowerarm_r"), AxisFwdTilt, 68.f);
            ApplyCSDelta(CSPose, BoneContainer, TEXT("lowerarm_r"), AxisYaw, -26.f);
        }
        else if (State.bCarryingBall)
        {
            if (State.bBallLowOffer)
            {
                ApplyCSDelta(CSPose, BoneContainer, TEXT("spine_02"), AxisFwdTilt, 6.f);
                ApplyCSDelta(CSPose, BoneContainer, TEXT("spine_03"), AxisFwdTilt, 6.f);
                ApplyCSDelta(CSPose, BoneContainer, TEXT("upperarm_l"), AxisFwdTilt, 42.f);
                ApplyCSDelta(CSPose, BoneContainer, TEXT("upperarm_l"), AxisYaw, 8.f);
                ApplyCSDelta(CSPose, BoneContainer, TEXT("lowerarm_l"), AxisFwdTilt, 16.f);
                ApplyCSDelta(CSPose, BoneContainer, TEXT("upperarm_r"), AxisFwdTilt, 42.f);
                ApplyCSDelta(CSPose, BoneContainer, TEXT("upperarm_r"), AxisYaw, -8.f);
                ApplyCSDelta(CSPose, BoneContainer, TEXT("lowerarm_r"), AxisFwdTilt, 16.f);
            }
            else
            {
                ApplyCSDelta(CSPose, BoneContainer, TEXT("upperarm_l"), AxisFwdTilt, 62.f + State.CarryBob);
                ApplyCSDelta(CSPose, BoneContainer, TEXT("upperarm_l"), AxisYaw, 5.f);
                ApplyCSDelta(CSPose, BoneContainer, TEXT("lowerarm_l"), AxisFwdTilt, 24.f);
                ApplyCSDelta(CSPose, BoneContainer, TEXT("upperarm_r"), AxisFwdTilt, 62.f + State.CarryBob);
                ApplyCSDelta(CSPose, BoneContainer, TEXT("upperarm_r"), AxisYaw, -5.f);
                ApplyCSDelta(CSPose, BoneContainer, TEXT("lowerarm_r"), AxisFwdTilt, 24.f);
            }
        }
        else if (State.bCarryingMat)
        {
            ApplyCSDelta(CSPose, BoneContainer, TEXT("upperarm_r"), AxisFwdTilt, 44.f + State.CarryBob);
            ApplyCSDelta(CSPose, BoneContainer, TEXT("upperarm_r"), AxisYaw, 10.f);
            ApplyCSDelta(CSPose, BoneContainer, TEXT("lowerarm_r"), AxisFwdTilt, 42.f);
        }

        if (State.ActionAlpha > 0.f)
        {
            if (State.ActionAnimKind == 1) // Throw swing
            {
                ApplyCSDelta(CSPose, BoneContainer, TEXT("spine_03"), AxisYaw, -16.f * State.ActionAlpha);
                ApplyCSDelta(CSPose, BoneContainer, TEXT("upperarm_r"), AxisFwdTilt, 72.f * State.ActionAlpha);
                ApplyCSDelta(CSPose, BoneContainer, TEXT("lowerarm_r"), AxisFwdTilt, 18.f * State.ActionAlpha);
            }
            else if (State.ActionAnimKind == 2) // Kick swing
            {
                ApplyCSDelta(CSPose, BoneContainer, TEXT("thigh_r"), AxisFwdTilt, 64.f * State.ActionAlpha);
                ApplyCSDelta(CSPose, BoneContainer, TEXT("calf_r"), AxisFwdTilt, 12.f * State.ActionAlpha);
            }
            else if (State.ActionAnimKind == 3 && !State.bCarryingBall && !State.bCarryingMat && !State.bBlowingHorn)
            {
                ApplyCSDelta(CSPose, BoneContainer, TEXT("upperarm_r"), AxisFwdTilt, 44.f * State.ActionAlpha);
                ApplyCSDelta(CSPose, BoneContainer, TEXT("lowerarm_r"), AxisFwdTilt, 18.f * State.ActionAlpha);
            }
        }
    }

    FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CSPose), Output.Pose);
    return true;
}
