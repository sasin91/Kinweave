#include "ReedVrykulAnimInstance.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimNodeBase.h"
#include "BoneContainer.h"
#include "BonePose.h"
#include "ReedPlayer.h"
#include "TwoBoneIK.h"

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
    // Bones below this one follow, whatever order the deltas are applied in.
    CSPose.SafeSetCSBoneTransforms({ FBoneTransform(CompactIdx, BoneCS) });
}

FCompactPoseBoneIndex FindBone(const FBoneContainer& Bones, FName Name)
{
    const int32 Index = Bones.GetPoseBoneIndexForBoneName(Name);
    return Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
}

void SolveLimb(FCSPose<FCompactPose>& CSPose, const FBoneContainer& Bones, const FName (&Names)[3],
    const FVector& Target, const FVector& Bend, float EndPitch)
{
    const FCompactPoseBoneIndex Index[3] = { FindBone(Bones, Names[0]), FindBone(Bones, Names[1]), FindBone(Bones, Names[2]) };
    if (!Index[0].IsValid() || !Index[1].IsValid() || !Index[2].IsValid()) return;
    FTransform Root = CSPose.GetComponentSpaceTransform(Index[0]);
    FTransform Joint = CSPose.GetComponentSpaceTransform(Index[1]);
    FTransform End = CSPose.GetComponentSpaceTransform(Index[2]);
    AnimationCore::SolveTwoBoneIK(Root, Joint, End, (Root.GetLocation() + Target) * 0.5 + Bend, Target, false, 1.0, 1.0);
    End.SetRotation((FQuat(FVector::XAxisVector, FMath::DegreesToRadians(EndPitch)) * End.GetRotation()).GetNormalized());
    CSPose.SafeSetCSBoneTransforms({ FBoneTransform(Index[0], Root), FBoneTransform(Index[1], Joint), FBoneTransform(Index[2], End) });
}

const FName LegBones[2][3] = { { "thigh_l", "calf_l", "foot_l" }, { "thigh_r", "calf_r", "foot_r" } };
const FName ArmBones[2][3] = { { "upperarm_l", "lowerarm_l", "hand_l" }, { "upperarm_r", "lowerarm_r", "hand_r" } };

// Puts the ankles over the gait's soles, lowering the pelvis just enough for both legs to reach.
void PoseLegs(FCSPose<FCompactPose>& CSPose, const FBoneContainer& Bones, const FReedVrykulAnimState& State)
{
    const FCompactPoseBoneIndex Pelvis = FindBone(Bones, "pelvis");
    if (!Pelvis.IsValid()) return;
    FVector Ankles[2];
    double Drop = 0.0;
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const FCompactPoseBoneIndex Hip = FindBone(Bones, LegBones[Side][0]);
        const FCompactPoseBoneIndex Knee = FindBone(Bones, LegBones[Side][1]);
        const FCompactPoseBoneIndex Foot = FindBone(Bones, LegBones[Side][2]);
        if (!Hip.IsValid() || !Knee.IsValid() || !Foot.IsValid()) return;
        const FVector HipAt = CSPose.GetComponentSpaceTransform(Hip).GetLocation();
        const FVector KneeAt = CSPose.GetComponentSpaceTransform(Knee).GetLocation();
        const FVector FootAt = CSPose.GetComponentSpaceTransform(Foot).GetLocation();
        // The idle clip stands on the ground, so its ankle height is the thickness of the foot.
        Ankles[Side] = State.Soles[Side] + FVector(0.0, 0.0, FootAt.Z);
        const double Reach = 0.985 * (FVector::Dist(HipAt, KneeAt) + FVector::Dist(KneeAt, FootAt));
        const double Across = FMath::Min(FVector::Dist2D(HipAt, Ankles[Side]), Reach);
        Drop = FMath::Max(Drop, HipAt.Z - Ankles[Side].Z - FMath::Sqrt(Reach * Reach - Across * Across));
    }
    FTransform PelvisCS = CSPose.GetComponentSpaceTransform(Pelvis);
    PelvisCS.AddToTranslation(FVector(0.0, 0.0, -FMath::Min(Drop, 25.0)));
    CSPose.SafeSetCSBoneTransforms({ FBoneTransform(Pelvis, PelvisCS) });
    for (int32 Side = 0; Side < 2; ++Side)
    {
        SolveLimb(CSPose, Bones, LegBones[Side], Ankles[Side], FVector(0.0, 60.0, 0.0), State.FootPitch[Side]);
    }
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
    Proxy.IdleSeq = IdleSeq;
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
    AnimClock += DeltaSeconds;
    PlayAlpha = FMath::FInterpConstantTo(PlayAlpha, State.bPlaying ? 1.f : 0.f, DeltaSeconds, 5.f);
    for (int32 Side = 0; Side < 2; ++Side)
    {
        // Let go from the last grip rather than from the feet.
        if (State.bPlaying) LastHands[Side] = State.Hands[Side];
        else State.Hands[Side] = LastHands[Side];
    }
    State.PlayAlpha = FMath::SmoothStep(0.f, 1.f, PlayAlpha);
    State.AnimTime = AnimClock;
    Proxy.State = State;
}

bool FReedVrykulAnimProxy::Evaluate(FPoseContext& Output)
{
    const FBoneContainer& BoneContainer = Output.Pose.GetBoneContainer();
    UAnimSequence* ActiveSeq = IdleSeq; // Everything that travels comes from the gait.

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
        PoseLegs(CSPose, BoneContainer, State);
        ApplyCSDelta(CSPose, BoneContainer, TEXT("spine_03"), AxisYaw, State.Chest.Yaw);
        ApplyCSDelta(CSPose, BoneContainer, TEXT("spine_03"), AxisFwdTilt, -State.Chest.Pitch);
        const bool bRightBusy = State.bBlowingHorn || State.bCarryingBall || State.bCarryingMat;
        for (int32 Side = 0; Side < 2; ++Side)
        {
            if (Side == 0 ? State.bCarryingBall : bRightBusy) continue;
            const float Free = 1.f - State.PlayAlpha;
            ApplyCSDelta(CSPose, BoneContainer, ArmBones[Side][0], AxisFwdTilt, State.Arms[Side].Pitch * Free);
            ApplyCSDelta(CSPose, BoneContainer, ArmBones[Side][0], AxisYaw, State.Arms[Side].Yaw * Free);
            ApplyCSDelta(CSPose, BoneContainer, ArmBones[Side][1], AxisFwdTilt, State.Elbows[Side] * Free);
        }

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

        if (State.PlayAlpha > 0.f)
        {
            for (int32 Side = 0; Side < 2; ++Side)
            {
                const FCompactPoseBoneIndex Hand = FindBone(BoneContainer, ArmBones[Side][2]);
                if (!Hand.IsValid()) continue;
                const FVector Hanging = CSPose.GetComponentSpaceTransform(Hand).GetLocation();
                // Elbows point down and out.
                SolveLimb(CSPose, BoneContainer, ArmBones[Side], FMath::Lerp(Hanging, State.Hands[Side], State.PlayAlpha),
                    FVector(Side == 0 ? 30.0 : -30.0, -15.0, -45.0), 0.f);
            }
        }
    }

    FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CSPose), Output.Pose);
    return true;
}
