#include "ReedPlayer.h"
#include "ReedVrykulAnimInstance.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "ReedBall.h"
#include "ReedClearing.h"
#include "ReedInstrument.h"
#include "ReedLocomotion.h"
#include "ReedMat.h"
#include "ReedWyrm.h"

namespace
{
    constexpr float FloorGap = 2.15f;           // CharacterMovement floats the capsule this far up.
    constexpr float SoleBelowKnee = 39.5f;
    constexpr float RunFullSpeed = 680.f;       // Speed at which the run pose is fully reached.
    constexpr float TurnPerCycle = 1.75f;       // Radians turned in place by one pair of steps.
    constexpr float MaxTurnCadence = 2.6f;      // Cycles per second.
    constexpr float LandingTime = 0.3f;
    constexpr float AimHoldTime = 0.5f;         // Face the camera this long after a throw or kick.
    constexpr float LeanDegrees = 10.f;         // At full acceleration.
    constexpr float LeanStiffness = 180.f;      // Slightly underdamped, so a stop settles.
    constexpr float LeanDamping = 16.f;
    constexpr float HeadLimit = 62.f;
}

UReedLocomotion* AReedPlayer::GetLocomotion() const
{
    return Cast<UReedLocomotion>(GetCharacterMovement());
}

bool AReedPlayer::IsHoldingItem() const
{
    TArray<AActor*> Attached;
    GetAttachedActors(Attached);
    return Attached.ContainsByPredicate([](const AActor* Actor) { return !Actor->IsA<AReedWyrm>(); });
}

bool AReedPlayer::CanJumpWhileFalling() const
{
    return GetLocomotion() && GetLocomotion()->CoyoteRemaining > 0.f;
}

FVector AReedPlayer::GetSoleLocation(bool bLeft) const
{
    const USceneComponent* ShinPivot = bLeft ? LeftShin : RightShin;
    return ShinPivot->GetComponentTransform().TransformPosition(FVector(0.0, 0.0, -SoleBelowKnee));
}

void AReedPlayer::SetDrawnOffset(const FVector& WorldOffset, const FQuat& Turn)
{
    // The wyrm hangs off the capsule. A rider has to stay in its saddle.
    if (MountedWyrm) DrawnRoot->SetRelativeTransform(FTransform::Identity);
    else DrawnRoot->SetRelativeLocationAndRotation(GetActorRotation().UnrotateVector(WorldOffset), Turn);
}

void AReedPlayer::FaceAim()
{
    AimFacingTimer = AimHoldTime;
    // Send any held-back move first, so the server aims with the yaw on this player's screen.
    if (UReedLocomotion* Move = GetLocomotion()) Move->FlushServerMoves();
}

void AReedPlayer::UpdateGait(float DeltaSeconds)
{
    const FRotator Facing(0.0, DrawnRoot->GetComponentRotation().Yaw, 0.0);
    const FVector DrawnLocation = DrawnRoot->GetComponentLocation();
    const FVector DrawnStep = bHasPrevGroundYaw ? DrawnLocation - PrevDrawnLocation : FVector::ZeroVector;
    PrevDrawnLocation = DrawnLocation;
    const FVector Velocity(GetVelocity().X, GetVelocity().Y, 0.0);
    float TurnRate = 0.f;
    FVector Acceleration = FVector::ZeroVector;
    if (bHasPrevGroundYaw && DeltaSeconds > KINDA_SMALL_NUMBER)
    {
        TurnRate = FMath::DegreesToRadians(FRotator::NormalizeAxis(Facing.Yaw - PrevGroundYaw)) / DeltaSeconds;
        Acceleration = Facing.UnrotateVector(Velocity - PrevGroundVelocity) / DeltaSeconds;
    }
    PrevGroundYaw = Facing.Yaw;
    PrevGroundVelocity = Velocity;
    bHasPrevGroundYaw = true;

    // Smoothing hides velocity steps on remote players without filtering the gait itself.
    GaitVelocity = FMath::VInterpTo(GaitVelocity, Facing.UnrotateVector(Velocity), DeltaSeconds, 28.f);
    GaitTurnRate = FMath::FInterpTo(GaitTurnRate, FMath::Clamp(TurnRate, -16.f, 16.f), DeltaSeconds, 15.f);
    const float Speed = GaitVelocity.Size();
    const bool bFalling = GetCharacterMovement()->IsFalling();
    const bool bStepping = !bFalling && (Speed > 15.f || FMath::Abs(GaitTurnRate) > 0.6f);
    GaitWeight = FMath::FInterpTo(GaitWeight, bStepping ? 1.f : 0.f, DeltaSeconds, bStepping ? 14.f : 10.f);
    AirWeight = FMath::FInterpTo(AirWeight, bFalling ? 1.f : 0.f, DeltaSeconds, bFalling ? 12.f : 20.f);
    RunAlpha = FMath::Clamp((Speed - 120.f) / (RunFullSpeed - 120.f), 0.f, 1.f);

    const ReedGait::FStride Stride = ReedGait::StrideFor(Speed);
    GaitDuty = Stride.Duty;
    GaitCadence = bFalling ? 0.f : FMath::Max(Speed / Stride.Length,
        FMath::Min(FMath::Abs(GaitTurnRate) / TurnPerCycle, MaxTurnCadence));
    float Advance = GaitCadence * DeltaSeconds;
    if (GetLocalRole() == ROLE_SimulatedProxy && Speed > 60.f && DeltaSeconds > KINDA_SMALL_NUMBER)
    {
        // Updates arrive unevenly, so a partner's body never moves at quite its reported speed.
        // Step by the ground it covers on this screen, or the planted foot slides by the difference.
        const float Covered = static_cast<float>(Facing.UnrotateVector(DrawnStep) | GaitVelocity) / Speed;
        Advance *= FMath::Clamp(Covered / (Speed * DeltaSeconds), 0.f, 3.f);
    }
    WalkPhase = FMath::Fmod(WalkPhase + Advance * UE_TWO_PI, 1000.f * UE_TWO_PI);

    // Hips turn part of the way into a strafe. Past the side, the legs run backwards instead.
    const float Travel = FMath::RadiansToDegrees(FMath::Atan2(GaitVelocity.Y, GaitVelocity.X));
    if (Speed > 40.f)
    {
        if (FMath::Abs(Travel) > 115.f) bBackpedalling = true;
        else if (FMath::Abs(Travel) < 80.f) bBackpedalling = false;
    }
    const float HipTravel = bBackpedalling ? FRotator::NormalizeAxis(Travel + 180.f) : Travel;
    const bool bKicking = ActionAnimKind == 2 && ActionAnimTimer > 0.f; // Square up to the ball.
    HipYaw = FMath::FInterpTo(HipYaw, bKicking ? 0.f : FMath::Clamp(HipTravel * 0.55f, -50.f, 50.f) *
        FMath::Clamp(Speed / 100.f, 0.f, 1.f), DeltaSeconds, 10.f);

    const float Cycle = WalkPhase / UE_TWO_PI;
    SwingForward = FMath::Cos((Cycle - (GaitDuty - 0.5f) * 0.5f) * UE_TWO_PI) * GaitWeight *
        GaitVelocity.X / FMath::Max(Speed, 60.f);

    // A walk vaults over the planted leg. A run sinks onto it and rises between footfalls.
    const float BobSize = FMath::Lerp(1.2f, -3.4f, RunAlpha);
    GaitBob = FMath::Cos((Cycle - GaitDuty * 0.5f) * 2.f * UE_TWO_PI) * BobSize * GaitWeight;
    const float HipToGround = GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + FloorGap + LeftLeg->GetRelativeLocation().Z;
    const float NeededDrop = HipToGround - ReedGait::HipHeightFor((Stride.HalfStance + 4.f * RunAlpha) * GaitWeight) +
        FMath::Max(0.f, -BobSize * 0.5f); // Allow for the run lean and bob as well.
    HipDrop = FMath::FInterpTo(HipDrop, FMath::Max(1.5f, NeededDrop) * (1.f - AirWeight), DeltaSeconds, 14.f);

    const float Step = FMath::Min(DeltaSeconds, 0.033f);
    const FVector2D LeanTarget(-FMath::Clamp(Acceleration.X / 2048.0, -1.2, 1.2) * LeanDegrees,
        FMath::Clamp(Acceleration.Y / 2048.0, -1.2, 1.2) * LeanDegrees);
    LeanVelocity += ((LeanTarget - Lean) * LeanStiffness - LeanVelocity * LeanDamping) * Step;
    Lean += LeanVelocity * Step;
}

void AReedPlayer::PoseLegs(float DeltaSeconds, float KickAlpha)
{
    const FTransform Body = RiderBody->GetRelativeTransform();
    const float GroundZ = -GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - FloorGap;
    const float Lift = FMath::Lerp(8.f, 24.f, RunAlpha) * GaitWeight;
    const float RiseAlpha = FMath::Clamp(GetVelocity().Z / 420.f, -1.f, 1.f);

    auto PoseLeg = [&](USceneComponent* Leg, USceneComponent* Knee, float Phase, const ReedGait::FLegPose& Rise,
        const ReedGait::FLegPose& Apex, const ReedGait::FLegPose& Fall, float Kick, bool& bPlanted,
        float& Pitch, float& Roll, float& Bend)
    {
        const FVector Rest = FRotator(0.f, HipYaw, 0.f).RotateVector(FVector(0.0, Leg->GetRelativeLocation().Y, 0.0));
        // Turning carries each foot round the body, so the feet can differ in speed and direction.
        const FVector Ground = GaitVelocity + FVector(-Rest.Y, Rest.X, 0.0) * GaitTurnRate;
        const FVector Half = GaitCadence > 0.01f
            ? (Ground * (GaitDuty * 0.5f / GaitCadence)).GetClampedToMaxSize(42.0) * GaitWeight : FVector::ZeroVector;
        float Travel, Raise;
        ReedGait::SoleAt(Phase, GaitDuty, Travel, Raise);
        bPlanted = Raise <= 0.f && AirWeight < 0.05f && GaitWeight > 0.95f && KickAlpha * Kick <= 0.f;

        const FVector Sole = Rest + Half * Travel + FVector(0.0, 0.0, GroundZ + Raise * Lift);
        const ReedGait::FLegPose Walk = ReedGait::SolveLeg(
            Body.InverseTransformPositionNoScale(Sole) - Leg->GetRelativeLocation());

        const ReedGait::FLegPose& Air = RiseAlpha >= 0.f ? Rise : Fall;
        const float AirAlpha = FMath::Abs(RiseAlpha);
        auto Mix = [&](float OnGround, float AtApex, float InAir)
        {
            return FMath::Lerp(OnGround, FMath::Lerp(AtApex, InAir, AirAlpha), AirWeight);
        };
        const float WantPitch = FMath::Lerp(Mix(Walk.Pitch, Apex.Pitch, Air.Pitch), 68.f, KickAlpha * Kick);
        const float WantKnee = FMath::Lerp(Mix(Walk.Knee, Apex.Knee, Air.Knee), -8.f, KickAlpha * Kick);
        Pitch = FMath::Lerp(Pitch, WantPitch, LegBlend);
        Roll = FMath::Lerp(Roll, Mix(Walk.Roll, Apex.Roll, Air.Roll), LegBlend);
        Bend = FMath::Lerp(Bend, WantKnee, LegBlend);
        Leg->SetRelativeRotation(FRotator(Pitch, 0.f, Roll));
        Knee->SetRelativeRotation(FRotator(Bend, 0.f, 0.f));
    };

    // Ease out of the saddle pose, then follow the gait exactly.
    LegBlend = FMath::Min(1.f, LegBlend + DeltaSeconds / 0.25f);
    const float Cycle = WalkPhase / UE_TWO_PI;
    float RightRoll = -CurrentLegRoll;
    PoseLeg(LeftLeg, LeftShin, Cycle, {36.f, 4.f, -60.f}, {44.f, 6.f, -74.f}, {18.f, 7.f, -26.f}, 0.f,
        bLeftPlanted, CurrentLeftLegPitch, CurrentLegRoll, CurrentLeftKnee);
    PoseLeg(RightLeg, RightShin, Cycle + 0.5f, {-12.f, -4.f, -22.f}, {20.f, -6.f, -54.f}, {6.f, -7.f, -18.f}, 1.f,
        bRightPlanted, CurrentRightLegPitch, RightRoll, CurrentRightKnee);
}

void AReedPlayer::UpdateRiderPosture(float DeltaSeconds)
{
    if (GetNetMode() == NM_DedicatedServer || !RiderBody)
    {
        return;
    }

    if (HornPoseRemaining > 0.f)
    {
        HornPoseRemaining = MountedWyrm ? 0.f : FMath::Max(0.f, HornPoseRemaining - DeltaSeconds);
        const float Raise = FMath::SmoothStep(0.f, .28f, FMath::Min(2.4f - HornPoseRemaining, HornPoseRemaining));
        Horn->SetRelativeRotation(FRotator(-55.f + Raise * 67.f, 18.f, 0.f));
        Horn->SetRelativeLocation(FVector(13, 0, 7) + FVector(12, 16, -32) * (1.f - Raise));
        if (HornPoseRemaining <= 0.f) Horn->SetVisibility(false, true);
    }
    ActionAnimTimer = FMath::Max(0.f, ActionAnimTimer - DeltaSeconds);
    const float ActionAlpha = ActionAnimTimer > 0.f ? FMath::Sin((ActionAnimTimer / 0.34f) * PI) : 0.f;
    const float TimeSec = GetWorld() ? static_cast<float>(GetWorld()->GetTimeSeconds()) : 0.f;

    float TargetRiderPitch = 0.f;
    float TargetRiderRoll = 0.f;
    float TargetChestYaw = 0.f;
    float TargetChestPitch = 0.f;
    float TargetHeadYaw = 0.f;
    float TargetCloakPitch = -8.f;
    float TargetLeftArmPitch = 0.f;
    float TargetRightArmPitch = 0.f;
    float TargetLeftElbow = 14.f;
    float TargetRightElbow = 14.f;
    float TargetLeftArmYaw = 0.f;
    float TargetRightArmYaw = 0.f;
    float TargetLeftLegPitch = 0.f;
    float TargetRightLegPitch = 0.f;
    float TargetLeftKnee = 0.f;
    float TargetRightKnee = 0.f;
    float TargetLegRoll = 0.f;
    float BodyZ = 0.f;
    float ChestTwist = 0.f;
    float CloakFlutter = 0.f;
    float LeftSwing = 0.f;
    float RightSwing = 0.f;
    FVector QuirkOffset = FVector::ZeroVector;
    FQuat QuirkQuat = FQuat::Identity;

    // Subtle look tracking for the head relative to actor yaw.
    if (const AController* C = GetController())
    {
        const float YawDiff = FRotator::NormalizeAxis(C->GetControlRotation().Yaw - GetActorRotation().Yaw);
        // On foot the body can face away from the camera. Look ahead again before the neck has to flip sides.
        const float LookFade = FMath::Clamp((150.f - FMath::Abs(YawDiff)) / 50.f, 0.f, 1.f);
        TargetHeadYaw = MountedWyrm ? FMath::Clamp(YawDiff * 0.45f, -30.f, 30.f)
            : FMath::Clamp(YawDiff * 0.8f, -HeadLimit, HeadLimit) * LookFade;
    }

    if (MountedWyrm)
    {
        MountBlendAlpha = FMath::Clamp(MountBlendAlpha + DeltaSeconds / 0.22f, 0.f, 1.f);
        const bool bGlidingFast = bTailwind && FlightSpeed >= 1350.f;
        const float SpeedFrac = FMath::Clamp(FlightSpeed / 2200.f, 0.f, 1.f);
        // UE pitch sign: negative pitch leans torso (+Z) forward toward +X.
        TargetRiderPitch = (bGlidingFast ? -28.f : -16.f) + FlightPitch * 0.55f;
        TargetRiderRoll = BankAngle * 0.55f;
        TargetChestPitch = FMath::Sin(TimeSec * 2.2f) * 1.6f;
        TargetCloakPitch = -FMath::Lerp(20.f, 68.f, SpeedFrac) + FMath::Sin(TimeSec * (4.f + 14.f * SpeedFrac)) * (3.f + 6.f * SpeedFrac);
        // Reach forward gripping the wyrm neck reins and bend knees cleanly around the saddle flanks.
        TargetLeftArmPitch = 56.f;
        TargetRightArmPitch = 56.f;
        TargetLeftElbow = 32.f;
        TargetRightElbow = 32.f;
        TargetLeftArmYaw = 12.f;
        TargetRightArmYaw = -12.f;
        TargetLeftLegPitch = 58.f;
        TargetRightLegPitch = 58.f;
        TargetLeftKnee = -62.f;
        TargetRightKnee = -62.f;
        // UE roll sign: +Roll splays left leg (-Y) outward; -Roll splays right leg (+Y) outward.
        TargetLegRoll = 34.f;
        bHasPrevGroundYaw = false;
        GaitVelocity = FVector::ZeroVector;
        Lean = LeanVelocity = FVector2D::ZeroVector;
        GaitTurnRate = GaitWeight = AirWeight = HipYaw = FallSpeed = LegBlend = 0.f;

        if (DashQuirkTimer > 0.f)
        {
            AReedWyrm::ComputeDashQuirk(
                MountedWyrm->GetProfile().DashQuirk, DashQuirkTimer, QuirkOffset, QuirkQuat);
        }
    }
    else
    {
        MountBlendAlpha = 1.f;
        const bool bFalling = GetCharacterMovement()->IsFalling();
        if (bFalling)
        {
            FallSpeed = FMath::Max(FallSpeed, static_cast<float>(-GetVelocity().Z));
        }
        else if (FallSpeed > 0.f)
        {
            if (FallSpeed > 150.f)
            {
                LandingDipTimer = LandingTime;
                LandingDipDepth = FMath::GetMappedRangeValueClamped(
                    FVector2f(150.f, 1000.f), FVector2f(3.f, 18.f), FallSpeed);
            }
            FallSpeed = 0.f;
        }
        // Drops quickly and recovers slowly. The planted feet bend the knees.
        const float Dip = LandingDipTimer > 0.f
            ? FMath::Sin(FMath::Pow(1.f - LandingDipTimer / LandingTime, 0.6f) * PI) * LandingDipDepth : 0.f;

        UpdateGait(DeltaSeconds);
        const float Breath = FMath::Sin(TimeSec * 2.618f) * (1.f - GaitWeight) * (1.f - AirWeight);
        BodyZ = GaitBob - HipDrop - Dip + Breath * 0.6f;
        const FVector TravelDir = GaitVelocity / FMath::Max(GaitVelocity.Size(), 60.0);
        TargetRiderPitch = -10.f * RunAlpha * TravelDir.X;
        TargetRiderRoll = 5.f * RunAlpha * TravelDir.Y;
        TargetChestPitch = Breath * 1.8f - Dip * 0.7f;
        TargetCloakPitch = -8.f + Breath * 2.2f - 36.f * RunAlpha * FMath::Max(0.f, TravelDir.X);
        CloakFlutter = FMath::Sin(WalkPhase * 2.f) * 5.f * RunAlpha * GaitWeight;
        TargetLeftArmPitch = TargetRightArmPitch = -6.f * RunAlpha;
        TargetLeftElbow = TargetRightElbow = FMath::Lerp(14.f, 74.f, RunAlpha) + Dip;
        if (bFalling)
        {
            const float Rise = FMath::Clamp(GetVelocity().Z / 420.f, -1.f, 1.f);
            // Drive the arms up on takeoff, gather at the apex, then spread them for balance.
            TargetLeftArmPitch = Rise > 0.f ? FMath::Lerp(28.f, 62.f, Rise) : FMath::Lerp(28.f, 50.f, -Rise);
            TargetRightArmPitch = Rise > 0.f ? FMath::Lerp(20.f, -26.f, Rise) : FMath::Lerp(20.f, 50.f, -Rise);
            TargetLeftElbow = TargetRightElbow = FMath::Lerp(46.f, 24.f, FMath::Max(0.f, -Rise));
            TargetLeftArmYaw = -58.f * FMath::Max(0.f, -Rise);
            TargetRightArmYaw = -TargetLeftArmYaw;
            TargetRiderPitch = Rise > 0.f ? -5.f * Rise : 4.f * Rise;
            TargetCloakPitch = FMath::Lerp(-30.f, Rise > 0.f ? -12.f : -64.f, FMath::Abs(Rise));
            CloakFlutter = FMath::Sin(TimeSec * 12.f) * 5.f * AirWeight;
        }
        ArmFreedom = FMath::FInterpTo(ArmFreedom, HornPoseRemaining > 0.f || IsHoldingItem() ? 0.f : 1.f, DeltaSeconds, 12.f);
        LeftSwing = RightSwing = ArmFreedom;
        ChestTwist = -FMath::Lerp(5.f, 13.f, RunAlpha) * SwingForward * FMath::Lerp(0.25f, 1.f, ArmFreedom);
        const AReedBall* HeldBall = nullptr;
        const AReedMat* HeldMat = nullptr;
        TArray<AActor*> Attached;
        GetAttachedActors(Attached);
        for (AActor* Actor : Attached)
        {
            if (!HeldBall) HeldBall = Cast<AReedBall>(Actor);
            if (!HeldMat) HeldMat = Cast<AReedMat>(Actor);
        }

        // The item rides on the capsule, so raise the hands as the body dips.
        const float CarryBob = -BodyZ;

        if (HornPoseRemaining > 0.f)
        {
            TargetChestYaw = 0.f;
            TargetHeadYaw = 0.f;
            // Left hand near the mouthpiece, right hand beneath the flared section.
            TargetRightArmPitch = 83.f;
            TargetRightElbow = 66.f;
            TargetRightArmYaw = -34.f;
            TargetLeftArmPitch = 81.f;
            TargetLeftElbow = 66.f;
            TargetLeftArmYaw = 52.f;
        }
        else if (HeldBall)
        {
            const bool bLowOffer = HeldBall->GetRootComponent() &&
                HeldBall->GetRootComponent()->GetRelativeLocation().Z < 0.0;
            if (bLowOffer)
            {
                TargetChestPitch = -14.f;
                TargetChestYaw *= 0.25f;
                TargetLeftArmPitch = 40.f;
                TargetRightArmPitch = 40.f;
                TargetLeftElbow = 16.f;
                TargetRightElbow = 16.f;
                TargetLeftArmYaw = 6.f;
                TargetRightArmYaw = -6.f;
            }
            else
            {
                TargetChestYaw *= 0.25f;
                TargetLeftArmPitch = 60.f + CarryBob;
                TargetRightArmPitch = 60.f + CarryBob;
                TargetLeftElbow = 22.f;
                TargetRightElbow = 22.f;
                TargetLeftArmYaw = 3.f;
                TargetRightArmYaw = -3.f;
            }
        }
        else if (HeldMat)
        {
            TargetChestYaw *= 0.45f;
            TargetRightArmPitch = 44.f + CarryBob;
            TargetRightElbow = 44.f;
            TargetRightArmYaw = 10.f;
            LeftSwing = 0.6f;
        }
        else if (const AReedInstrument* Instrument = GetHeldInstrument())
        {
            TargetChestYaw *= 0.25f;
            if (Instrument->GetKind() == EReedInstrumentKind::Flute)
            {
                // Hands stacked along the reed, the left nearer the mouth.
                const float BlowSway = Instrument->IsSounding() ? FMath::Sin(TimeSec * 3.1f) * 3.f : 0.f;
                TargetHeadYaw = 0.f;
                TargetChestPitch = BlowSway;
                TargetLeftArmPitch = 55.f + CarryBob;
                TargetLeftElbow = 85.f;
                TargetLeftArmYaw = 48.f;
                TargetRightArmPitch = 50.f + BlowSway + CarryBob;
                TargetRightElbow = 60.f;
                TargetRightArmYaw = -37.f;
            }
            else
            {
                // Left hand grips the hoop. The right falls to the middle or out to the rim.
                const float Strike = Instrument->GetStrike();
                TargetLeftArmPitch = 48.f + CarryBob;
                TargetLeftElbow = 46.f;
                TargetLeftArmYaw = 5.f;
                TargetRightArmPitch = 60.f - 10.f * Strike + CarryBob;
                TargetRightElbow = 70.f - 34.f * Strike;
                TargetRightArmYaw = Instrument->WasLastNoteHigh() ? -14.f : -32.f;
                TargetChestPitch -= 4.f * Strike;
            }
        }

        if (ActionAlpha > 0.f)
        {
            if (ActionAnimKind == 1) // Throw
            {
                TargetRightArmPitch = FMath::Lerp(TargetRightArmPitch, 86.f, ActionAlpha);
                TargetRightElbow = FMath::Lerp(TargetRightElbow, 10.f, ActionAlpha);
                TargetChestYaw += -22.f * ActionAlpha;
                RightSwing *= 1.f - ActionAlpha;
            }
            else if (ActionAnimKind == 2) // Kick
            {
                TargetRiderPitch += 8.f * ActionAlpha;
            }
            else if (ActionAnimKind == 3 && !HeldBall && !HeldMat) // Interact reach
            {
                TargetRightArmPitch = FMath::Lerp(TargetRightArmPitch, 48.f, ActionAlpha);
                TargetChestPitch += -10.f * ActionAlpha;
            }
        }
    }

    const float InterpSpeed = MountedWyrm ? 10.f : 12.f;
    CurrentRiderPitch = FMath::FInterpTo(CurrentRiderPitch, TargetRiderPitch, DeltaSeconds, InterpSpeed);
    CurrentRiderRoll = FMath::FInterpTo(CurrentRiderRoll, TargetRiderRoll, DeltaSeconds, InterpSpeed);
    CurrentChestYaw = FMath::FInterpTo(CurrentChestYaw, TargetChestYaw, DeltaSeconds, InterpSpeed);
    CurrentChestPitch = FMath::FInterpTo(CurrentChestPitch, TargetChestPitch, DeltaSeconds, 8.f);
    CurrentHeadYaw = FMath::FInterpTo(CurrentHeadYaw, TargetHeadYaw, DeltaSeconds, 8.f);
    CurrentCloakPitch = FMath::FInterpTo(CurrentCloakPitch, TargetCloakPitch, DeltaSeconds, 9.f);
    CurrentLeftArmPitch = FMath::FInterpTo(CurrentLeftArmPitch, TargetLeftArmPitch, DeltaSeconds, InterpSpeed);
    CurrentRightArmPitch = FMath::FInterpTo(CurrentRightArmPitch, TargetRightArmPitch, DeltaSeconds, InterpSpeed);
    CurrentLeftElbow = FMath::FInterpTo(CurrentLeftElbow, TargetLeftElbow, DeltaSeconds, InterpSpeed);
    CurrentRightElbow = FMath::FInterpTo(CurrentRightElbow, TargetRightElbow, DeltaSeconds, InterpSpeed);
    CurrentLeftArmYaw = FMath::FInterpTo(CurrentLeftArmYaw, TargetLeftArmYaw, DeltaSeconds, InterpSpeed);
    CurrentRightArmYaw = FMath::FInterpTo(CurrentRightArmYaw, TargetRightArmYaw, DeltaSeconds, InterpSpeed);

    float ChestYaw = CurrentChestYaw;
    if (MountedWyrm)
    {
        CurrentLeftLegPitch = FMath::FInterpTo(CurrentLeftLegPitch, TargetLeftLegPitch, DeltaSeconds, InterpSpeed);
        CurrentRightLegPitch = FMath::FInterpTo(CurrentRightLegPitch, TargetRightLegPitch, DeltaSeconds, InterpSpeed);
        CurrentLeftKnee = FMath::FInterpTo(CurrentLeftKnee, TargetLeftKnee, DeltaSeconds, InterpSpeed);
        CurrentRightKnee = FMath::FInterpTo(CurrentRightKnee, TargetRightKnee, DeltaSeconds, InterpSpeed);
        CurrentLegRoll = FMath::FInterpTo(CurrentLegRoll, TargetLegRoll, DeltaSeconds, InterpSpeed);

        // Wyrm root sits at (0, 0, -82); saddle cushion top is at local Z ~ +49 (-33 player space).
        // SeatedOffset (4, 0, 92) seats RiderBody at (4, 0, +10) cleanly on top of the saddle.
        const FVector WyrmPivotOffset(0.0, 0.0, -82.0);
        const FVector SeatedOffset(4.0, 0.0, 92.0);
        const FQuat LeanRot = FRotator(CurrentRiderPitch, 0.f, CurrentRiderRoll).Quaternion();
        const FVector TargetLoc = WyrmPivotOffset + QuirkOffset + QuirkQuat.RotateVector(SeatedOffset);
        const float SmoothAlpha = FMath::InterpEaseOut(0.f, 1.f, MountBlendAlpha, 2.0f);
        const float ArcZ = FMath::Sin(SmoothAlpha * PI) * 28.f;
        RiderBody->SetRelativeLocation(FMath::Lerp(FVector(0.0, 0.0, -10.0), TargetLoc, SmoothAlpha) + FVector(0.0, 0.0, ArcZ));
        RiderBody->SetRelativeRotation(QuirkQuat * LeanRot);
        LeftLeg->SetRelativeRotation(FRotator(CurrentLeftLegPitch, 0.f, CurrentLegRoll));
        RightLeg->SetRelativeRotation(FRotator(CurrentRightLegPitch, 0.f, -CurrentLegRoll));
        LeftShin->SetRelativeRotation(FRotator(CurrentLeftKnee, 0.f, 0.f));
        RightShin->SetRelativeRotation(FRotator(CurrentRightKnee, 0.f, 0.f));
    }
    else
    {
        const float PelvisTwist = 5.f * SwingForward;
        const FQuat LeanRot = FRotator(CurrentRiderPitch + Lean.X, 0.f, CurrentRiderRoll + Lean.Y).Quaternion();
        RiderBody->SetRelativeLocation(FVector(0.0, 0.0, BodyZ));
        RiderBody->SetRelativeRotation(LeanRot * FRotator(0.f, HipYaw + PelvisTwist, 0.f).Quaternion());
        PoseLegs(DeltaSeconds, ActionAnimKind == 2 ? ActionAlpha : 0.f);
        // The chest keeps facing the way the actor does while the hips work beneath it.
        ChestYaw += ChestTwist - HipYaw - PelvisTwist;
    }

    // Swing comes straight from the gait. Filtering it would lag a fast run.
    const float ArmSwing = SwingForward * FMath::Lerp(12.f, 44.f, RunAlpha);
    LeftSwing *= -ArmSwing;
    RightSwing *= ArmSwing;
    if (ChestPivot) ChestPivot->SetRelativeRotation(FRotator(CurrentChestPitch, ChestYaw, 0.f));
    if (HeadPivot) HeadPivot->SetRelativeRotation(FRotator(0.f, CurrentHeadYaw - ChestTwist, 0.f));
    if (CloakPivot) CloakPivot->SetRelativeRotation(FRotator(CurrentCloakPitch + CloakFlutter, 0.f, 0.f));
    if (LeftArm) LeftArm->SetRelativeRotation(FRotator(CurrentLeftArmPitch + LeftSwing, CurrentLeftArmYaw, 0.f));
    if (RightArm) RightArm->SetRelativeRotation(FRotator(CurrentRightArmPitch + RightSwing, CurrentRightArmYaw, 0.f));
    if (LeftForearm) LeftForearm->SetRelativeRotation(FRotator(CurrentLeftElbow + LeftSwing * 0.3f, 0.f, 0.f));
    if (RightForearm) RightForearm->SetRelativeRotation(FRotator(CurrentRightElbow + RightSwing * 0.3f, 0.f, 0.f));
}

FReedVrykulAnimState AReedPlayer::GetVrykulAnimState() const
{
    FReedVrykulAnimState Out;
    const FTransform& Skel = GetMesh()->GetComponentTransform();
    const float StandingZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - FloorGap;
    const USceneComponent* Hips[] = { LeftLeg, RightLeg };
    const USceneComponent* Knees[] = { LeftShin, RightShin };
    const USceneComponent* Shoulders[] = { LeftArm, RightArm };
    const USceneComponent* Forearms[] = { LeftForearm, RightForearm };
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const FVector Sole = GetSoleLocation(Side == 0);
        Out.Soles[Side] = Skel.InverseTransformPosition(Sole);
        // Flat on the ground, then trailing with the shin as it lifts.
        const float Lifted = FMath::Clamp(static_cast<float>(Sole.Z - StandingZ) / 14.f, 0.f, 1.f);
        const float ShinPitch = Hips[Side]->GetRelativeRotation().Pitch + Knees[Side]->GetRelativeRotation().Pitch;
        Out.FootPitch[Side] = FMath::Clamp(ShinPitch * 0.7f, -55.f, 25.f) * Lifted;
        Out.Arms[Side] = Shoulders[Side]->GetRelativeRotation();
        Out.Elbows[Side] = Forearms[Side]->GetRelativeRotation().Pitch;
    }
    Out.Chest = ChestPivot->GetRelativeRotation();
    if (const AReedInstrument* Instrument = GetHeldInstrument())
    {
        Out.bPlaying = true;
        FVector Left(-3, -6, -6), Right(12, 6, -6);
        if (Instrument->GetKind() == EReedInstrumentKind::Drum)
        {
            // Left hand on the hoop. The right falls to the middle or out to the rim.
            Left = FVector(2, -25, -3);
            Right = FVector(-3, Instrument->WasLastNoteHigh() ? 27 : 17, FMath::Lerp(20.f, 7.f, Instrument->GetStrike()));
        }
        const FTransform& Held = Instrument->GetActorTransform();
        Out.Hands[0] = Skel.InverseTransformPosition(Held.TransformPosition(Left));
        Out.Hands[1] = Skel.InverseTransformPosition(Held.TransformPosition(Right));
    }
    Out.bMounted = (MountedWyrm != nullptr);
    Out.bFastGlide = (bTailwind && FlightSpeed >= 1350.f);
    Out.bBlowingHorn = (HornPoseRemaining > 0.f);
    Out.HeadYaw = HeadPivot->GetRelativeRotation().Yaw;
    Out.CarryBob = FMath::Sin(WalkPhase * 2.f) * (GetVelocity().Size2D() > 15.0 ? 2.5f : 0.f);

    TArray<AActor*> Attached;
    GetAttachedActors(Attached);
    for (AActor* Actor : Attached)
    {
        if (const AReedBall* Ball = Cast<AReedBall>(Actor))
        {
            Out.bCarryingBall = true;
            Out.bBallLowOffer = Ball->GetRootComponent() &&
                Ball->GetRootComponent()->GetRelativeLocation().Z < 0.0;
        }
        else if (Cast<AReedMat>(Actor))
        {
            Out.bCarryingMat = true;
        }
    }
    return Out;
}

void AReedPlayer::UpdateOnFoot(float DeltaSeconds)
{
    bHasLastAimYaw = false;
    UReedLocomotion* Move = GetLocomotion();
    if (!Move || !IsLocallyControlled()) return; // Remote input arrives in saved moves.

    AimFacingTimer = FMath::Max(0.f, AimFacingTimer - DeltaSeconds);
    Move->bFaceAim = AimFacingTimer > 0.f || IsHoldingItem();

    if (bWasFallingOnFoot && Move->IsMovingOnGround() && JumpBufferTimer > 0.f)
    {
        Jump();
        JumpBufferTimer = 0.f;
    }
    JumpBufferTimer = FMath::Max(0.f, JumpBufferTimer - DeltaSeconds);
    bWasFallingOnFoot = Move->IsFalling();

    if (AReedClearing::SurfaceAt(GetWorld(), GetActorLocation()) == EReedSurface::Shallows &&
        !AReedClearing::IsFord(GetActorLocation()) && AReedClearing::IsSurgeActive(GetWorld()->GetTimeSeconds()))
    {
        AddMovementInput(FVector(0.0, 1.0, 0.0), 0.35f);
    }
}

void AReedPlayer::MoveOnFoot(float Forward, float Right)
{
    // Hands full means facing the camera, where a backpedal is never a sprint.
    const bool bMovingOnFoot = FMath::Abs(Forward) > 0.1f || FMath::Abs(Right) > 0.1f;
    const bool bCanSprint = bMovingOnFoot && (Forward > -0.1f || !IsHoldingItem());
    if (!bMovingOnFoot) bGamepadSprintToggled = false;
    const bool bWantedSprint = (bSprintKeyDown || bGamepadSprintToggled) && bCanSprint;
#if WITH_EDITOR
    const bool bReadSprintInput = Scenario.IsEmpty();
#else
    constexpr bool bReadSprintInput = true;
#endif
    if (bReadSprintInput && !MountedWyrm && bWantedSprint != bSprinting)
    {
        SetSprinting(bWantedSprint);
    }
    const FRotationMatrix Heading(FRotator(0.f, MountedWyrm ? GetActorRotation().Yaw : GetControlRotation().Yaw, 0.f));
    if (Forward != 0.f) AddMovementInput(Heading.GetUnitAxis(EAxis::X), Forward);
    if (Right != 0.f) AddMovementInput(Heading.GetUnitAxis(EAxis::Y), Right);
}

void AReedPlayer::SetSprinting(bool bInSprinting)
{
    // Saved moves carry this to the server, which sets bSprinting for everyone else.
    bSprinting = bInSprinting && !MountedWyrm;
    if (UReedLocomotion* Move = GetLocomotion()) Move->bWantsToSprint = bSprinting;
}

void AReedPlayer::OnSprintOrSurgePressed()
{
    if (bGameMenuOpen) return;
    if (MountedWyrm)
    {
        GustSurge();
    }
    else
    {
        bSprintKeyDown = true;
    }
}

void AReedPlayer::OnSprintReleased()
{
    bSprintKeyDown = false;
}

void AReedPlayer::ToggleGamepadSprint()
{
    if (bGameMenuOpen || MountedWyrm) return;
    bGamepadSprintToggled = !bGamepadSprintToggled;
}

void AReedPlayer::JumpOrWingbeatPressed()
{
    if (bGameMenuOpen) return;
    if (MountedWyrm)
    {
        Wingbeat();
    }
    else
    {
        // Coyote time is part of the predicted move, so a late jump is an ordinary jump.
        const UReedLocomotion* Move = GetLocomotion();
        if (Move && (Move->IsMovingOnGround() || (Move->CoyoteRemaining > 0.f && JumpCurrentCount == 0)))
        {
            Jump();
        }
        else
        {
            JumpBufferTimer = 0.12f;
        }
    }
}

void AReedPlayer::JumpOrWingbeatReleased()
{
    if (!MountedWyrm)
    {
        StopJumping();
    }
}
