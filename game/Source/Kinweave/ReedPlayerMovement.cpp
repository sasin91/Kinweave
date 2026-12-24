#include "ReedPlayer.h"

#include "Camera/CameraComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "ReedBall.h"
#include "ReedClearing.h"
#include "ReedCreature.h"
#include "ReedInstrument.h"
#include "ReedMat.h"
#include "ReedWyrm.h"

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
    float BobZ = 0.f;
    FVector QuirkOffset = FVector::ZeroVector;
    FQuat QuirkQuat = FQuat::Identity;

    // Subtle look tracking for the head relative to actor yaw.
    if (const AController* C = GetController())
    {
        const float YawDiff = FRotator::NormalizeAxis(C->GetControlRotation().Yaw - GetActorRotation().Yaw);
        TargetHeadYaw = FMath::Clamp(YawDiff * 0.45f, -30.f, 30.f);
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

        if (DashQuirkTimer > 0.f)
        {
            AReedWyrm::ComputeDashQuirk(
                MountedWyrm->GetProfile().DashQuirk, DashQuirkTimer, QuirkOffset, QuirkQuat);
        }
    }
    else
    {
        MountBlendAlpha = 1.f;
        const float CurYaw = GetActorRotation().Yaw;
        float YawRate = 0.f;
        if (bHasPrevGroundYaw && DeltaSeconds > KINDA_SMALL_NUMBER)
        {
            YawRate = FMath::Clamp(FRotator::NormalizeAxis(CurYaw - PrevGroundYaw) / DeltaSeconds, -260.f, 260.f);
        }
        PrevGroundYaw = CurYaw;
        bHasPrevGroundYaw = true;

        const float GroundSpeed = GetVelocity().Size2D();
        const bool bFalling = GetCharacterMovement() && GetCharacterMovement()->IsFalling();
        if (bFalling)
        {
            TargetLeftLegPitch = 20.f;
            TargetRightLegPitch = -14.f;
            TargetLeftKnee = -36.f;
            TargetRightKnee = -18.f;
            TargetLeftArmPitch = -24.f;
            TargetRightArmPitch = -24.f;
            TargetLeftElbow = 28.f;
            TargetRightElbow = 28.f;
            TargetCloakPitch = -48.f + FMath::Sin(TimeSec * 12.f) * 5.f;
        }
        else if (GroundSpeed > 15.f)
        {
            const float RateScale = bSprinting ? 1.25f : 1.0f;
            WalkPhase += DeltaSeconds * FMath::Clamp(GroundSpeed / 120.f, 2.f, 10.f) * RateScale;
            const float SwingAmp = FMath::Clamp(GroundSpeed / 460.f, 0.f, 1.2f);
            const float SinP = FMath::Sin(WalkPhase);
            const float CosP = FMath::Cos(WalkPhase);
            const float LegSwing = SinP * 32.f * SwingAmp;
            const float ArmSwing = -SinP * 28.f * SwingAmp;
            TargetLeftLegPitch = LegSwing;
            TargetRightLegPitch = -LegSwing;
            TargetLeftKnee = -FMath::Max(0.f, -CosP) * (bSprinting ? 55.f : 38.f) * SwingAmp;
            TargetRightKnee = -FMath::Max(0.f, CosP) * (bSprinting ? 55.f : 38.f) * SwingAmp;
            TargetLeftArmPitch = ArmSwing;
            TargetRightArmPitch = -ArmSwing;
            TargetLeftElbow = FMath::Lerp(28.f, bSprinting ? 72.f : 50.f, FMath::Max(0.f, -SinP));
            TargetRightElbow = FMath::Lerp(28.f, bSprinting ? 72.f : 50.f, FMath::Max(0.f, SinP));
            TargetChestYaw = SinP * (bSprinting ? 13.f : 7.f) * SwingAmp;
            BobZ = FMath::Abs(SinP) * (bSprinting ? 5.0f : 2.8f) * SwingAmp;
            TargetRiderRoll = FMath::Clamp(-YawRate * 0.045f, -10.f, 10.f);
            TargetCloakPitch = (bSprinting ? -42.f : -22.f) * FMath::Clamp(SwingAmp, 0.4f, 1.f) + FMath::Sin(WalkPhase * 2.f) * 5.f;
            if (bSprinting)
            {
                TargetRiderPitch = -10.f;
            }
        }
        else
        {
            // Idle breathing rhythm & gentle cloak settle.
            const float Breath = FMath::Sin(TimeSec * 2.618f);
            TargetChestPitch = Breath * 1.8f;
            BobZ = Breath * 0.9f;
            TargetCloakPitch = -8.f + Breath * 2.2f;
        }
        if (LandingDipTimer > 0.f)
        {
            const float Dip = FMath::Sin((LandingDipTimer / 0.22f) * PI);
            TargetLeftLegPitch = FMath::Lerp(TargetLeftLegPitch, 26.f, Dip);
            TargetRightLegPitch = FMath::Lerp(TargetRightLegPitch, 26.f, Dip);
            TargetLeftKnee = FMath::Lerp(TargetLeftKnee, -44.f, Dip);
            TargetRightKnee = FMath::Lerp(TargetRightKnee, -44.f, Dip);
            TargetLeftElbow = FMath::Lerp(TargetLeftElbow, 42.f, Dip);
            TargetRightElbow = FMath::Lerp(TargetRightElbow, 42.f, Dip);
        }
        const AReedBall* HeldBall = nullptr;
        const AReedMat* HeldMat = nullptr;
        TArray<AActor*> Attached;
        GetAttachedActors(Attached);
        for (AActor* Actor : Attached)
        {
            if (!HeldBall) HeldBall = Cast<AReedBall>(Actor);
            if (!HeldMat) HeldMat = Cast<AReedMat>(Actor);
        }

        const float CarryBob = GroundSpeed > 15.f
            ? FMath::Sin(WalkPhase * 2.f) * 2.5f
            : FMath::Sin(TimeSec * 2.618f) * 1.2f;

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
            TargetLeftArmPitch *= 0.6f;
        }
        else if (const AReedInstrument* Instrument = GetHeldInstrument())
        {
            TargetChestYaw *= 0.25f;
            if (Instrument->GetKind() == EReedInstrumentKind::Flute)
            {
                // Hands stacked along the reed, the left nearer the mouth.
                const float Breath = Instrument->IsSounding() ? FMath::Sin(TimeSec * 3.1f) * 3.f : 0.f;
                TargetHeadYaw = 0.f;
                TargetChestPitch = Breath;
                TargetLeftArmPitch = 55.f;
                TargetLeftElbow = 85.f;
                TargetLeftArmYaw = 48.f;
                TargetRightArmPitch = 50.f + Breath;
                TargetRightElbow = 60.f;
                TargetRightArmYaw = -37.f;
            }
            else
            {
                // Left hand grips the hoop. The right falls to the middle or out to the rim.
                const float Strike = Instrument->GetStrike();
                TargetLeftArmPitch = 48.f;
                TargetLeftElbow = 46.f;
                TargetLeftArmYaw = 5.f;
                TargetRightArmPitch = 60.f - 10.f * Strike;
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
            }
            else if (ActionAnimKind == 2) // Kick
            {
                TargetRightLegPitch = FMath::Lerp(TargetRightLegPitch, 68.f, ActionAlpha);
                TargetRightKnee = FMath::Lerp(TargetRightKnee, 8.f, ActionAlpha);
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
    CurrentLeftLegPitch = FMath::FInterpTo(CurrentLeftLegPitch, TargetLeftLegPitch, DeltaSeconds, InterpSpeed);
    CurrentRightLegPitch = FMath::FInterpTo(CurrentRightLegPitch, TargetRightLegPitch, DeltaSeconds, InterpSpeed);
    CurrentLeftKnee = FMath::FInterpTo(CurrentLeftKnee, TargetLeftKnee, DeltaSeconds, InterpSpeed);
    CurrentRightKnee = FMath::FInterpTo(CurrentRightKnee, TargetRightKnee, DeltaSeconds, InterpSpeed);
    CurrentLegRoll = FMath::FInterpTo(CurrentLegRoll, TargetLegRoll, DeltaSeconds, InterpSpeed);

    if (MountedWyrm)
    {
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
    }
    else
    {
        const float DipZ = (LandingDipTimer > 0.f)
            ? -12.f * FMath::Sin((LandingDipTimer / 0.22f) * PI)
            : 0.f;
        RiderBody->SetRelativeLocation(FVector(0.0, 0.0, DipZ + BobZ));
        RiderBody->SetRelativeRotation(FRotator(CurrentRiderPitch, 0.f, CurrentRiderRoll));
    }

    if (ChestPivot) ChestPivot->SetRelativeRotation(FRotator(CurrentChestPitch, CurrentChestYaw, 0.f));
    if (HeadPivot) HeadPivot->SetRelativeRotation(FRotator(0.f, CurrentHeadYaw, 0.f));
    if (CloakPivot) CloakPivot->SetRelativeRotation(FRotator(CurrentCloakPitch, 0.f, 0.f));
    if (LeftArm) LeftArm->SetRelativeRotation(FRotator(CurrentLeftArmPitch, CurrentLeftArmYaw, 0.f));
    if (RightArm) RightArm->SetRelativeRotation(FRotator(CurrentRightArmPitch, CurrentRightArmYaw, 0.f));
    if (LeftForearm) LeftForearm->SetRelativeRotation(FRotator(CurrentLeftElbow, 0.f, 0.f));
    if (RightForearm) RightForearm->SetRelativeRotation(FRotator(CurrentRightElbow, 0.f, 0.f));
    if (LeftLeg) LeftLeg->SetRelativeRotation(FRotator(CurrentLeftLegPitch, 0.f, CurrentLegRoll));
    if (RightLeg) RightLeg->SetRelativeRotation(FRotator(CurrentRightLegPitch, 0.f, -CurrentLegRoll));
    if (LeftShin) LeftShin->SetRelativeRotation(FRotator(CurrentLeftKnee, 0.f, 0.f));
    if (RightShin) RightShin->SetRelativeRotation(FRotator(CurrentRightKnee, 0.f, 0.f));
}

void AReedPlayer::UpdateOnFoot(float DeltaSeconds)
{
    bHasLastAimYaw = false;
    if (UCharacterMovementComponent* Move = GetCharacterMovement())
    {
        if (Move->IsMovingOnGround())
        {
            if (bWasFallingOnFoot)
            {
                LandingDipTimer = 0.22f;
                bUsedCoyoteJump = false;
                if (JumpBufferTimer > 0.f && IsLocallyControlled())
                {
                    Jump();
                    JumpBufferTimer = 0.f;
                    bUsedCoyoteJump = true;
                }
            }
            CoyoteTimer = 0.14f;
        }
        else
        {
            CoyoteTimer = FMath::Max(0.f, CoyoteTimer - DeltaSeconds);
        }
        JumpBufferTimer = FMath::Max(0.f, JumpBufferTimer - DeltaSeconds);
        bWasFallingOnFoot = Move->IsFalling();

        switch (AReedClearing::SurfaceAt(GetWorld(), GetActorLocation()))
        {
        case EReedSurface::Clay:
            Move->MaxWalkSpeed = bSprinting ? 540.f : 480.f;
            Move->GroundFriction = 0.65f;
            Move->BrakingDecelerationWalking = 160.f;
            Move->MaxAcceleration = 480.f;
            break;
        case EReedSurface::Shallows:
        {
            const bool bAtFord = AReedClearing::IsFord(GetActorLocation());
            bool bHasCurrentSense = false;
            if (bAtFord)
            {
                for (TActorIterator<AReedCreature> It(GetWorld()); It; ++It)
                {
                    if (It->Slot == Slot)
                    {
                        bHasCurrentSense = It->bHasCurrentSense;
                        break;
                    }
                }
            }
            if (bAtFord && bHasCurrentSense)
            {
                Move->MaxWalkSpeed = bSprinting ? 580.f : 450.f;
                Move->GroundFriction = 7.f;
                Move->BrakingDecelerationWalking = 1800.f;
                Move->MaxAcceleration = 1800.f;
            }
            else
            {
                Move->MaxWalkSpeed = bSprinting ? 390.f : 320.f;
                Move->GroundFriction = 3.5f;
                Move->BrakingDecelerationWalking = 900.f;
                Move->MaxAcceleration = 1200.f;
                if (!bAtFord && IsLocallyControlled() && AReedClearing::IsSurgeActive(GetWorld()->GetTimeSeconds()))
                {
                    AddMovementInput(FVector(0.0, 1.0, 0.0), 0.35f);
                }
            }
            break;
        }
        case EReedSurface::Grass:
        case EReedSurface::Mat:
        default:
            Move->MaxWalkSpeed = bSprinting ? 680.f : 460.f;
            Move->GroundFriction = 8.f;
            Move->BrakingDecelerationWalking = 2048.f;
            Move->MaxAcceleration = 2048.f;
            break;
        }
    }
}

void AReedPlayer::MoveOnFoot(float Forward, float Right)
{
    const bool bMovingOnFoot = (Forward > 0.1f || FMath::Abs(Right) > 0.1f);
    if (!bMovingOnFoot) bGamepadSprintToggled = false;
    const bool bWantedSprint = (bSprintKeyDown || bGamepadSprintToggled) && bMovingOnFoot;
#if WITH_EDITOR
    const bool bReadSprintInput = Scenario.IsEmpty();
#else
    constexpr bool bReadSprintInput = true;
#endif
    if (bReadSprintInput && !MountedWyrm && bWantedSprint != bSprinting)
    {
        SetSprinting(bWantedSprint);
    }
    if (Forward != 0.f) AddMovementInput(GetActorForwardVector(), Forward);
    if (Right != 0.f) AddMovementInput(GetActorRightVector(), Right);
}

void AReedPlayer::SetSprinting(bool bInSprinting)
{
    if (bSprinting == bInSprinting) return;
    bSprinting = bInSprinting;
    if (!HasAuthority())
    {
        ServerSetSprinting(bInSprinting);
    }
}

void AReedPlayer::ServerSetSprinting_Implementation(bool bNewSprinting)
{
    bSprinting = MountedWyrm ? false : bNewSprinting;
}

void AReedPlayer::ServerCoyoteJump_Implementation()
{
    if (MountedWyrm) return;
    UCharacterMovementComponent* Move = GetCharacterMovement();
    if (Move && Move->IsFalling() && CoyoteTimer > 0.f && !bUsedCoyoteJump)
    {
        LaunchCharacter(FVector(0.f, 0.f, Move->JumpZVelocity), false, true);
        CoyoteTimer = 0.f;
        bUsedCoyoteJump = true;
    }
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
        UCharacterMovementComponent* Move = GetCharacterMovement();
        if (Move && Move->IsMovingOnGround())
        {
            Jump();
            CoyoteTimer = 0.f;
            bUsedCoyoteJump = true;
        }
        else if (Move && CoyoteTimer > 0.f && !bUsedCoyoteJump)
        {
            LaunchCharacter(FVector(0.f, 0.f, Move->JumpZVelocity), false, true);
            if (!HasAuthority()) ServerCoyoteJump();
            CoyoteTimer = 0.f;
            bUsedCoyoteJump = true;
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
