#include "ReedPlayer.h"

#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Components/InputComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/InputSettings.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Net/UnrealNetwork.h"
#include "ReedBall.h"
#include "ReedClearing.h"
#include "ReedControlsOverlay.h"
#include "ReedCreature.h"
#include "ReedBasket.h"
#include "ReedCameraRig.h"
#include "ReedForage.h"
#include "ReedInstrument.h"
#include "ReedJam.h"
#include "ReedLocomotion.h"
#include "ReedMat.h"
#include "ReedWyrm.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"
#include "ReedGameMode.h"
#include "ReedShapes.h"

#if WITH_EDITOR
namespace
{
void SmokeKey(APlayerController* PC, const FKey& Key, bool bDown)
{
    PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f));
}

void SmokeTap(APlayerController* PC, const FKey& Key)
{
    SmokeKey(PC, Key, true);
    SmokeKey(PC, Key, false);
}

double YawGap(double A, double B)
{
    return FMath::Abs(FRotator::NormalizeAxis(A - B));
}

// How far a sole travels over the ground between the first and last frame of each stance.
struct FSoleProbe
{
    FVector Start[2] = {};
    FVector Last[2] = {};
    bool bDown[2] = {};
    int32 Stances = 0;
    double WorstDrift = 0;
    double Path = 0;
    double Time = 0;
    double MinHeight = 1000;
    double MaxHeight = -1000;
    bool bDrawn = false;

    void Sample(const AReedPlayer* Player, float DeltaSeconds)
    {
        for (int32 Foot = 0; Foot < 2; ++Foot)
        {
            const bool bPlanted = Player->IsFootPlanted(Foot == 0);
            // The drawn foot when there is a body to draw, otherwise the gait's own sole.
            const FVector Sole = bDrawn
                ? Player->GetMesh()->GetBoneLocation(Foot == 0 ? TEXT("foot_l") : TEXT("foot_r"))
                : Player->GetSoleLocation(Foot == 0);
            if (bPlanted && bDown[Foot])
            {
                Path += FVector::Dist2D(Sole, Last[Foot]);
                Time += DeltaSeconds;
                WorstDrift = FMath::Max(WorstDrift, FVector::Dist2D(Sole, Start[Foot]));
            }
            else if (bPlanted)
            {
                Start[Foot] = Sole;
                ++Stances;
            }
            if (bPlanted)
            {
                MinHeight = FMath::Min(MinHeight, Sole.Z);
                MaxHeight = FMath::Max(MaxHeight, Sole.Z);
            }
            Last[Foot] = Sole;
            bDown[Foot] = bPlanted;
        }
    }
    void Lift() { bDown[0] = bDown[1] = false; }
    double Speed() const { return Time > 0 ? Path / Time : -1; }
};

// Direction of a released ball. A throw is read well clear of the hands, because a client first blends the
// ball from where it was holding it to where the server released it. A kicked ball stops sooner.
struct FBallProbe
{
    FVector From = FVector::ZeroVector;
    FVector Near = FVector::ZeroVector;
    bool bNear = false;
    double Clear = 120;

    bool Sample(const FVector& At, double& OutYaw)
    {
        const double Away = FVector::Dist2D(At, From);
        if (!bNear && Away >= Clear)
        {
            bNear = true;
            Near = At;
        }
        if (!bNear || FVector::Dist2D(At, Near) < 250.) return false;
        OutYaw = (At - Near).Rotation().Yaw;
        return true;
    }
};
}

struct AReedPlayer::FSmokeProbe
{
    FString Mode;
    int32 Step = 0;
    double T = 0;     // Since the step began.
    double PrevT = -1;
    bool bNewStep = true;
    double NextTry = 0;
    int32 Tries = 0;
    int32 Leg = 0;
    double Worst = 0;
    double Travel = 0;
    double Peak = 0;
    double BaseZ = 0;
    double Aim = 0;
    double BodyGap = 0;
    bool bFlag = false;
    bool bGaveUp = false;
    int32 Corrections = 0;
    FVector Mark = FVector::ZeroVector;
    FSoleProbe Soles;
    FSoleProbe DrawnFeet;
    double HeadScale = 1000;
    double HeadLow = 1000;
    double HeadHigh = -1000;
    FBallProbe Ball;

    // Watcher
    int32 SprintStarts = 0;
    bool bLastSprint = false;
    double SteadyYaw = 0;
    double SteadyFor = 0;
    int32 FacingSamples = 0;
    int32 Quarter = -1;
    double Recent = 0;
    double Held = 0;
    int32 RecentSamples = 0;
    int32 HeldSamples = 0;
    double StepMiss = 0;
    double WorstStepMiss = 0;
    int32 StepSamples = 0;
    bool bBallPlayed = false;
    bool bSawHeld = false;

    // Jam
    bool bBaseline = false;
    bool bSounding = false;
    double SpanStart = 0;
    double HolderGoneAt = -1;

    void Restart()
    {
        T = 0;
        bNewStep = true;
    }
    void Next()
    {
        ++Step;
        Restart();
        NextTry = 0;
        Tries = 0;
        Worst = Travel = Peak = 0;
        bFlag = false;
    }
    bool Due(double At) const { return PrevT < At && T >= At; }
    bool Every(double Interval)
    {
        if (T < NextTry) return false;
        NextTry = T + Interval;
        ++Tries;
        return true;
    }
};

bool AReedPlayer::SmokeSteer(const FVector& Point, double StopAt)
{
    const FVector To = (Point - GetActorLocation()) * FVector(1, 1, 0);
    if (To.Size() <= StopAt) return true;
    AddMovementInput(To.GetSafeNormal(), 1.f);
    return false;
}

void AReedPlayer::SmokeFrame(float DeltaSeconds)
{
    APlayerController* PC = GetController<APlayerController>();
    if (!Probe || !PC || !IsLocallyControlled()) return;
    if (Probe->bNewStep)
    {
        Probe->bNewStep = false;
        Probe->PrevT = -DeltaSeconds;
    }
    else
    {
        Probe->PrevT = Probe->T;
        Probe->T += DeltaSeconds;
    }
    if (Probe->Mode == TEXT("feel-run")) SmokeFeel(PC, DeltaSeconds);
    else if (Probe->Mode == TEXT("feel-watch")) SmokeFeelWatch(DeltaSeconds);
    else if (Probe->Mode == TEXT("zoom")) SmokeZoom(PC);
    else SmokeJam(PC);
}

void AReedPlayer::SmokeFeel(APlayerController* PC, float DeltaSeconds)
{
    FSmokeProbe& P = *Probe;
    TActorIterator<AReedBall> Balls(GetWorld());
    if (!Balls) return;
    AReedBall* Ball = *Balls;
    UReedLocomotion* Move = GetLocomotion();
    const double Body = GetActorRotation().Yaw;
    const double Speed = GetVelocity().Size2D();
    const double Heading = GetVelocity().Rotation().Yaw;
    const FKey Keys[] = { EKeys::D, EKeys::S, EKeys::A, EKeys::W };
    const TCHAR* Names[] = { TEXT("right"), TEXT("back"), TEXT("left"), TEXT("ahead") };

    switch (P.Step)
    {
    case 0: // Both players in, and joining corrections behind us.
    {
        int32 Players = 0;
        for (TActorIterator<AReedPlayer> It(GetWorld()); It; ++It) Players += It->Slot > 0;
        if (Players < 2) P.T = 0;
        if (P.T < 1.5) return;
        P.Aim = Body;
        P.Mark = GetActorLocation();
        P.Next();
        break;
    }
    case 1: // Stand still while the camera goes all the way round.
        PC->SetControlRotation(FRotator(0, P.Aim + 180. * P.T, 0));
        P.Worst = FMath::Max(P.Worst, YawGap(Body, P.Aim));
        if (P.T < 2.) return;
        UE_LOG(LogTemp, Display, TEXT("ReedTest feel-orbit body-turned=%.2f moved=%.2f"),
            P.Worst, FVector::Dist2D(GetActorLocation(), P.Mark));
        P.Leg = 0;
        P.Next();
        break;
    case 2: // A square with the camera held still: right, back, left, ahead.
        PC->SetControlRotation(FRotator(0, 180, 0));
        if (P.Due(0)) SmokeKey(PC, Keys[P.Leg], true);
        if (P.T >= .6)
        {
            P.Worst = FMath::Max(P.Worst, YawGap(Body, Heading));
            P.Travel = YawGap(Heading, 180.);
        }
        if (P.T < .9) return;
        SmokeKey(PC, Keys[P.Leg], false);
        UE_LOG(LogTemp, Display, TEXT("ReedTest feel-run %s camera-to-travel=%.1f body-to-travel=%.2f speed=%.0f"),
            Names[P.Leg], P.Travel, P.Worst, Speed);
        ++P.Leg;
        if (P.Leg < 4)
        {
            P.Restart();
            P.Worst = 0;
            return;
        }
        P.Next();
        break;
    case 3: // A steady walk in a straight line across the grass.
        if (P.Due(0)) SmokeKey(PC, EKeys::W, true);
        if (P.T >= .7) P.Soles.Sample(this, DeltaSeconds);
        if (P.T >= .7 && GetMesh()->GetSkeletalMeshAsset())
        {
            P.DrawnFeet.bDrawn = true;
            // The built head and horn hang from the hidden head bone. They need its motion but not its hiding.
            const USceneComponent* HeadAnchor = Horn->GetAttachParent();
            const double HeadZ = GetActorTransform().InverseTransformPosition(HeadAnchor->GetComponentLocation()).Z;
            P.HeadScale = FMath::Min(P.HeadScale, HeadAnchor->GetComponentScale().GetAbsMin());
            P.HeadLow = FMath::Min(P.HeadLow, HeadZ);
            P.HeadHigh = FMath::Max(P.HeadHigh, HeadZ);
            P.DrawnFeet.Sample(this, DeltaSeconds);
        }
        if (P.T < 2.4) return;
        SmokeKey(PC, EKeys::W, false);
        UE_LOG(LogTemp, Display,
            TEXT("ReedTest feel-soles speed=%.0f stances=%d planted-time=%.2f planted-speed=%.1f worst-drift=%.2f height=%.2f..%.2f"),
            Speed, P.Soles.Stances, P.Soles.Time, P.Soles.Speed(), P.Soles.WorstDrift, P.Soles.MinHeight, P.Soles.MaxHeight);
        UE_LOG(LogTemp, Display, TEXT("ReedTest feel-drawn p%d stances=%d planted-speed=%.1f worst-drift=%.2f height=%.2f..%.2f head-scale=%.2f head-travel=%.2f head=%s"),
            Slot, P.DrawnFeet.Stances, P.DrawnFeet.Speed(), P.DrawnFeet.WorstDrift, P.DrawnFeet.MinHeight, P.DrawnFeet.MaxHeight,
            P.HeadScale, P.HeadHigh - P.HeadLow,
            *GetActorTransform().InverseTransformPosition(GetMesh()->GetBoneLocation(TEXT("head"))).ToString());
        P.Next();
        break;
    case 4: // Hold sprint to full speed, then toggle it while changing direction.
        PC->SetControlRotation(FRotator::ZeroRotator);
        if (P.Due(0))
        {
            P.Corrections = Move->GetCorrectionCount();
            SmokeKey(PC, EKeys::W, true);
            SmokeKey(PC, EKeys::LeftShift, true);
        }
        P.Peak = FMath::Max(P.Peak, Speed);
        if (P.T >= 1.2)
        {
            const int32 Toggle = FMath::FloorToInt32((P.T - 1.2) / .3);
            if (Toggle >= P.Tries)
            {
                P.Tries = Toggle + 1;
                SmokeKey(PC, EKeys::LeftShift, Toggle % 2 != 0);
            }
            const int32 Leg = FMath::FloorToInt32((P.T - 1.2) / 1.1) % 2;
            if ((Leg == 1) != P.bFlag)
            {
                P.bFlag = !P.bFlag;
                SmokeKey(PC, EKeys::W, !P.bFlag);
                SmokeKey(PC, EKeys::S, P.bFlag);
            }
        }
        if (P.T < 7.2) return;
        for (const FKey& Key : { EKeys::W, EKeys::S, EKeys::LeftShift }) SmokeKey(PC, Key, false);
        UE_LOG(LogTemp, Display, TEXT("ReedTest feel-sprint peak=%.0f toggles=%d"), P.Peak, P.Tries);
        P.Next();
        break;
    case 5: // Leave time for corrections still in flight.
        if (P.T < .8) return;
        UE_LOG(LogTemp, Display, TEXT("ReedTest feel-corrections during-sprint=%d since-join=%d"),
            Move->GetCorrectionCount() - P.Corrections, Move->GetCorrectionCount());
        P.Leg = 0;
        P.Next();
        break;
    case 6: // One standing jump and one on the run.
        if (P.Due(0))
        {
            P.BaseZ = GetActorLocation().Z;
            P.Travel = 0;
            if (P.Leg == 1) SmokeKey(PC, EKeys::W, true);
        }
        if (P.Due(.3)) SmokeKey(PC, EKeys::SpaceBar, true);
        if (P.Due(.5)) SmokeKey(PC, EKeys::SpaceBar, false);
        P.Peak = FMath::Max(P.Peak, GetActorLocation().Z - P.BaseZ);
        if (Move->IsFalling()) P.Travel += DeltaSeconds;
        if (P.T < 1.6) return;
        SmokeKey(PC, EKeys::W, false);
        UE_LOG(LogTemp, Display, TEXT("ReedTest feel-jump %s apex=%.1f air=%.3f"),
            P.Leg ? TEXT("running") : TEXT("standing"), P.Peak, P.Travel);
        if (++P.Leg < 2)
        {
            P.Restart();
            P.Peak = 0;
            return;
        }
        P.Next();
        break;
    case 7: // Run at the loose ball with the camera looking back the other way, then kick.
    {
        const double ToBall = (Ball->GetActorLocation() - GetActorLocation()).Rotation().Yaw;
        if (!P.bFlag && FVector::Dist2D(Ball->GetActorLocation(), GetActorLocation()) > 260.) P.Aim = ToBall + 160.;
        PC->SetControlRotation(FRotator(0, P.Aim, 0));
        if (P.T > 8. && !P.bGaveUp)
        {
            P.bGaveUp = true;
            UE_LOG(LogTemp, Error, TEXT("ReedTest gave-up: feel never reached the ball"));
        }
        if (P.T < .6 || !SmokeSteer(Ball->GetActorLocation(), 130.)) return;
        P.BodyGap = YawGap(Body, P.Aim);
        P.Ball = {};
        P.Ball.From = Ball->GetActorLocation();
        SmokeTap(PC, EKeys::RightMouseButton);
        P.Next();
        break;
    }
    case 8:
    case 13:
    {
        double Yaw = 0;
        const bool bFound = !Ball->GetHolder() && P.Ball.Sample(Ball->GetActorLocation(), Yaw);
        if (!bFound && P.T < 2.5) return;
        UE_LOG(LogTemp, Display, TEXT("ReedTest feel-%s body-to-camera=%.1f ball-to-camera=%.2f"),
            P.Step == 8 ? TEXT("kick") : TEXT("throw"), P.BodyGap, bFound ? YawGap(Yaw, P.Aim) : 999.);
        P.Next();
        break;
    }
    case 9: // Fetch the ball and let it rise into both hands.
        if (Ball->GetHolder() == this)
        {
            P.Leg = 0;
            P.Next();
            return;
        }
        if (P.T > 20. && !P.bGaveUp)
        {
            P.bGaveUp = true;
            UE_LOG(LogTemp, Error, TEXT("ReedTest gave-up: feel never held the ball"));
        }
        PC->SetControlRotation(FRotator(0, (Ball->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0));
        if (SmokeSteer(Ball->GetActorLocation(), 120.) && P.Every(.4)) SmokeTap(PC, EKeys::E);
        break;
    case 10: // Head for open grass so the strafes stay clear of the banks.
        if (P.T > 10. && !P.bGaveUp)
        {
            P.bGaveUp = true;
            UE_LOG(LogTemp, Error, TEXT("ReedTest gave-up: feel could not carry the ball"));
        }
        if (!SmokeSteer(FVector(-600, 0, 0), 80.) || P.T < 1.) return;
        P.Next();
        break;
    case 11: // The same square, now with hands full.
        PC->SetControlRotation(FRotator(0, 0, 0));
        if (P.Due(.5)) SmokeKey(PC, Keys[P.Leg], true);
        if (P.T >= 1.1)
        {
            P.Worst = FMath::Max(P.Worst, YawGap(Body, 0.));
            P.Travel = YawGap(Heading, 0.);
        }
        if (P.T < 1.4) return;
        SmokeKey(PC, Keys[P.Leg], false);
        UE_LOG(LogTemp, Display, TEXT("ReedTest feel-carry %s camera-to-travel=%.1f body-to-camera=%.2f speed=%.0f held=%d"),
            Names[P.Leg], P.Travel, P.Worst, Speed, Ball->GetHolder() == this);
        if (++P.Leg < 4)
        {
            P.T = .5 - DeltaSeconds; // The camera is already settled.
            P.PrevT = P.T;
            P.Worst = 0;
            return;
        }
        P.Next();
        break;
    case 12: // Whip the camera round and throw before the body can follow.
        if (P.T < .5)
        {
            PC->SetControlRotation(FRotator(0, 180, 0));
            return;
        }
        if (!P.bFlag)
        {
            P.bFlag = true;
            P.Aim = 10.;
            PC->SetControlRotation(FRotator(0, P.Aim, 0));
            return; // One frame, so the yaw has been on this player's screen.
        }
        P.BodyGap = YawGap(Body, P.Aim);
        P.Ball = {};
        P.Ball.Clear = 350;
        P.Ball.From = Ball->GetActorLocation();
        SmokeTap(PC, EKeys::LeftMouseButton);
        P.Next();
        break;
    case 14:
        UE_LOG(LogTemp, Display, TEXT("ReedTest feel-done corrections=%d"), Move->GetCorrectionCount());
        P.Next();
        break;
    default:
        break;
    }
}

void AReedPlayer::SmokeFeelWatch(float DeltaSeconds)
{
    // Everything here comes from the server. The runner cannot influence it locally.
    FSmokeProbe& P = *Probe;
    TActorIterator<AReedBall> Balls(GetWorld());
    AReedPlayer* Runner = nullptr;
    for (TActorIterator<AReedPlayer> It(GetWorld()); It; ++It)
    {
        if (*It != this) Runner = *It;
    }
    if (!Balls || !Runner || P.Step > 0) return;

    const double Speed = Runner->GetVelocity().Size2D();
    if (Runner->bSprinting && !P.bLastSprint) ++P.SprintStarts;
    P.bLastSprint = Runner->bSprinting;
    if (Runner->bSprinting) P.Peak = FMath::Max(P.Peak, Speed);
    if (Balls->GetActorLocation().Size2D() > 60.) P.bBallPlayed = true;

    const double Heading = Runner->GetVelocity().Rotation().Yaw;
    if (Speed < 300. || YawGap(Heading, P.SteadyYaw) > 8.)
    {
        P.SteadyYaw = Heading;
        P.SteadyFor = 0;
        P.Recent = P.Held = 0;
        P.RecentSamples = P.HeldSamples = 0;
        P.Quarter = -1;
        P.Soles.Lift();
    }
    else
    {
        P.SteadyFor += DeltaSeconds;
    }
    // A kick turns the body to the camera for a moment, so stop at the first one.
    if (P.SteadyFor >= .6 && !P.bBallPlayed && !Runner->GetCharacterMovement()->IsFalling())
    {
        // At a reversal the body turns while the runner still slides the old way. Hold each quarter second
        // of samples back until the heading has survived it.
        const int32 Quarter = FMath::FloorToInt32(P.SteadyFor * 4.);
        if (Quarter != P.Quarter)
        {
            P.Quarter = Quarter;
            P.Worst = FMath::Max(P.Worst, P.Held);
            P.FacingSamples += P.HeldSamples;
            P.Held = P.Recent;
            P.HeldSamples = P.RecentSamples;
            P.Recent = 0;
            P.RecentSamples = 0;
        }
        P.Recent = FMath::Max(P.Recent, YawGap(Runner->GetActorRotation().Yaw, Heading));
        ++P.RecentSamples;
        if (!Runner->bSprinting && FMath::Abs(Speed - 460.) < 20.)
        {
            P.Soles.Sample(Runner, DeltaSeconds);
            // Tells an uneven body from a wrong pose: how far each frame's step misses the replicated velocity.
            const double Miss = FVector::Dist2D(Runner->GetActorLocation(), P.Mark + Runner->GetVelocity() * DeltaSeconds);
            P.StepMiss += Miss;
            P.WorstStepMiss = FMath::Max(P.WorstStepMiss, Miss);
            ++P.StepSamples;
        }
        else P.Soles.Lift();
    }

    P.Mark = Runner->GetActorLocation();

    if (Balls->GetHolder() == Runner) P.bSawHeld = true;
    else if (P.bSawHeld)
    {
        UE_LOG(LogTemp, Display, TEXT("ReedTest feel-seen sprint-starts=%d peak=%.0f body-to-travel=%.2f samples=%d"),
            P.SprintStarts, P.Peak, P.Worst, P.FacingSamples);
        UE_LOG(LogTemp, Display, TEXT("ReedTest feel-seen-soles stances=%d planted-speed=%.1f worst-drift=%.2f body-step-miss=%.2f worst-step-miss=%.2f"),
            P.Soles.Stances, P.Soles.Speed(), P.Soles.WorstDrift, P.StepMiss / FMath::Max(1, P.StepSamples), P.WorstStepMiss);
        P.Next();
    }
}

void AReedPlayer::SmokeZoom(APlayerController* PC)
{
    FSmokeProbe& P = *Probe;
    constexpr double Settle = 1.8;
    auto Report = [this](const TCHAR* Label)
    {
        UE_LOG(LogTemp, Display, TEXT("ReedTest zoom %s foot=%.1f mounted=%.1f arm=%.1f camera=%.1f riding=%d menu=%d"),
            Label, CameraRig->GetTargetDistance(false), CameraRig->GetTargetDistance(true), CameraArm->TargetArmLength,
            FVector::Dist(ViewCamera->GetComponentLocation(), CameraArm->GetComponentLocation()),
            IsMounted(), bGameMenuOpen);
    };
    // Each entry zooms at the start and reports once the arm has had time to follow.
    auto Zoom = [&](float First, float Second, const TCHAR* Label)
    {
        if (P.Due(0))
        {
            CameraRig->AddZoom(First);
            if (Second != 0.f) CameraRig->AddZoom(Second);
        }
        if (P.T < Settle) return;
        Report(Label);
        P.Next();
    };
    auto Ride = [&](bool bRide, const TCHAR* Label)
    {
        if (IsMounted() != bRide)
        {
            if (P.T > 15. && !P.bGaveUp)
        {
            P.bGaveUp = true;
            UE_LOG(LogTemp, Error, TEXT("ReedTest gave-up: zoom could not change mount for %s"), Label);
        }
            P.Peak = P.T;
            if (!bRide)
            {
                if (P.Every(.4)) SmokeTap(PC, EKeys::X);
                return;
            }
            const AReedWyrm* Mine = nullptr;
            for (TActorIterator<AReedWyrm> It(GetWorld()); It; ++It)
            {
                if (It->Slot == Slot) Mine = *It;
            }
            if (Mine && SmokeSteer(Mine->GetActorLocation(), 240.) && P.Every(.4)) SmokeTap(PC, EKeys::E);
            return;
        }
        if (P.T < P.Peak + Settle) return;
        Report(Label);
        P.Next();
    };
    auto Wheel = [&](const TCHAR* Label)
    {
        if (P.Due(.2)) PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseWheelAxis, IE_Axis, 1.f, 1));
        if (P.T < Settle) return;
        Report(Label);
        P.Next();
    };

    switch (P.Step)
    {
    case 0: if (P.T >= 1.) { Report(TEXT("start")); P.Next(); } break;
    case 1: Zoom(30.f, 0.f, TEXT("foot-in")); break;
    case 2: Zoom(-30.f, 0.f, TEXT("foot-out")); break;
    case 3: Zoom(30.f, -3.f, TEXT("foot-chosen")); break;
    case 4: Ride(true, TEXT("ride-first")); break;
    case 5: Zoom(30.f, 0.f, TEXT("ride-in")); break;
    case 6: Zoom(-30.f, 0.f, TEXT("ride-out")); break;
    case 7: Zoom(2.f, 0.f, TEXT("ride-chosen")); break;
    case 8: Ride(false, TEXT("foot-again")); break;
    case 9: Ride(true, TEXT("ride-again")); break;
    case 10: Ride(false, TEXT("foot-last")); break;
    case 11: Wheel(TEXT("wheel-before")); break;
    case 12:
    case 14:
        if (P.Due(0)) SmokeTap(PC, EKeys::Escape);
        if (P.T >= .4) P.Next();
        break;
    case 13: Wheel(TEXT("wheel-menu")); break;
    case 15: Wheel(TEXT("wheel-after")); break;
    case 16:
        UE_LOG(LogTemp, Display, TEXT("ReedTest zoom-done"));
        P.Next();
        break;
    default: break;
    }
}

void AReedPlayer::SmokeJam(APlayerController* PC)
{
    FSmokeProbe& P = *Probe;
    AReedJam* Jam = AReedJam::Get(GetWorld());
    AReedInstrument* Drum = nullptr;
    AReedInstrument* Flute = nullptr;
    for (TActorIterator<AReedInstrument> It(GetWorld()); It; ++It)
    {
        (It->GetKind() == EReedInstrumentKind::Drum ? Drum : Flute) = *It;
    }
    if (!Jam || !Drum || !Flute) return;
    const bool bLoss = P.Mode == TEXT("jam-loss");
    const double Now = GetWorld()->GetTimeSeconds();

    // Every stretch of flute on this peer, whoever plays it.
    if (!Flute->GetHolder() && P.HolderGoneAt < 0) P.HolderGoneAt = Now;
    if (Flute->GetHolder()) P.HolderGoneAt = -1;
    if (Flute->IsSounding() != P.bSounding)
    {
        P.bSounding = !P.bSounding;
        if (P.bSounding) P.SpanStart = Now;
        else
        {
            UE_LOG(LogTemp, Display, TEXT("ReedTest jam-span p%d seconds=%.2f held=%d after-holder=%.2f"),
                Slot, Now - P.SpanStart, Flute->GetHolder() != nullptr, P.HolderGoneAt < 0 ? 0. : Now - P.HolderGoneAt);
        }
    }

    auto Press = [this](bool bHigh, int32 Degree)
    {
        UE_LOG(LogTemp, Display, TEXT("ReedTest jam-press p%d degree=%d"), Slot, Degree);
        PressNote(bHigh);
    };

    if (P.Step == 0)
    {
        if (!P.bBaseline)
        {
            P.bBaseline = true; // The campfire can arrive after this player does.
            UE_LOG(LogTemp, Display, TEXT("ReedTest jam-before p%d vigor=%.4f morale=%.4f"),
                Slot, Jam->VigorScale(), Jam->GetMorale());
        }
        if (Drum->GetHolder() && Flute->GetHolder())
        {
            P.Next();
            return;
        }
        if (GetHeldInstrument()) return;
        // The flute player waits, so each has only one instrument in reach.
        if (Slot == 2 && !Drum->GetHolder()) return;
        if (Slot == 2 && !P.bFlag)
        {
            P.bFlag = SmokeSteer(FVector(170, 920, 0), 60.);
            return;
        }
        if (SmokeSteer((Slot == 1 ? Drum : Flute)->GetActorLocation(), 100.) && P.Every(.4)) Interact();
        return;
    }
    if (P.Step > 1)
    {
        SmokeJamRefusals(PC);
        return;
    }

    if (bLoss)
    {
        constexpr int32 Notes = 20;
        for (int32 Note = 0; Slot == 2 && Note < Notes; ++Note)
        {
            const double At = 1. + Note * 1.9;
            if (P.Due(At)) Press(Note % 2 != 0, Note % 2 ? 7 : 2);
            if (P.Due(At + .45)) ReleaseNote(Note % 2 != 0);
        }
        if (P.Due(1. + Notes * 1.9 + 2.))
        {
            UE_LOG(LogTemp, Display, TEXT("ReedTest jam-quiet p%d sounding=%d"), Slot, Flute->IsSounding());
        }
        return;
    }

    if (Slot == 1)
    {
        for (int32 Beat = 0; Beat < 28; ++Beat)
        {
            if (P.Due(1. + Beat * .45)) Press(Beat % 3 == 2, Beat % 3 == 2 ? 1 : 0);
        }
    }
    else
    {
        // Climb the five bands of the view, first low then high.
        for (int32 Note = 0; Note < 10; ++Note)
        {
            const double At = 1.2 + Note * 1.15;
            if (P.Due(At - .15)) PC->SetControlRotation(FRotator(-20 + 10 * (Note % 5), PC->GetControlRotation().Yaw, 0));
            if (P.Due(At)) Press(Note >= 5, Note);
            if (P.Due(At + .6)) ReleaseNote(Note >= 5);
        }
    }
    if (P.Due(13.4)) UE_LOG(LogTemp, Display, TEXT("ReedTest jam-silence p%d"), Slot);
    if (P.Mode == TEXT("jam-split"))
    {
        if (P.Due(17.)) UE_LOG(LogTemp, Display, TEXT("ReedTest jam-done p%d"), Slot);
        return;
    }

    if (Slot == 1)
    {
        if (P.Due(17.))
        {
            UE_LOG(LogTemp, Display, TEXT("ReedTest jam-burst-begin"));
            for (int32 Hit = 0; Hit < 20; ++Hit) PressNote(false);
            UE_LOG(LogTemp, Display, TEXT("ReedTest jam-burst-end"));
        }
        if (P.Due(18.)) UE_LOG(LogTemp, Display, TEXT("ReedTest jam-roll-begin"));
        if (P.T >= 18. && P.T < 19.5) PressNote(true);
        if (P.Due(19.5)) UE_LOG(LogTemp, Display, TEXT("ReedTest jam-roll-end"));
        if (P.Due(21.)) UE_LOG(LogTemp, Display, TEXT("ReedTest jam-forge-ready"));
        if (P.T >= 22.5 && P.T < 23.5)
        {
            // A modified client can skip its own limit and call the server directly. Two calls a frame, because
            // Unreal relays only two unreliable multicasts per net update and would hide a missing server limit.
            UFunction* NoteOn = Drum->FindFunctionChecked(TEXT("ServerNoteOn"));
            for (uint8 Degree : { 0, 0 }) Drum->ProcessEvent(NoteOn, &Degree);
            if (P.Due(22.5))
            {
                uint8 Missing = 9; // A drum has no ninth degree.
                Drum->ProcessEvent(NoteOn, &Missing);
            }
        }
        if (P.Due(24.)) UE_LOG(LogTemp, Display, TEXT("ReedTest jam-forge-done"));
    }
    else
    {
        if (P.Due(25.)) UE_LOG(LogTemp, Display, TEXT("ReedTest jam-long-note"));
        if (P.Due(25.)) Press(true, 9);
        if (P.Due(27.)) ReleaseNote(true);
    }
    if (P.T >= 28.5) P.Next();
}

void AReedPlayer::SmokeJamRefusals(APlayerController* PC)
{
    FSmokeProbe& P = *Probe;
    TActorIterator<AReedBall> Ball(GetWorld());
    AReedMat* Mat = nullptr;
    for (TActorIterator<AReedMat> It(GetWorld()); It; ++It)
    {
        if (!Mat || It->GetActorLocation().Y < Mat->GetActorLocation().Y) Mat = *It;
    }
    AReedInstrument* Flute = nullptr;
    for (TActorIterator<AReedInstrument> It(GetWorld()); It; ++It)
    {
        if (It->GetKind() == EReedInstrumentKind::Flute) Flute = *It;
    }
    AReedWyrm* Wyrm = nullptr;
    for (TActorIterator<AReedWyrm> It(GetWorld()); It; ++It)
    {
        if (It->Slot == Slot) Wyrm = *It;
    }
    if (!Ball || !Mat || !Wyrm || !Flute) return;
    if (P.T > 15. && P.Step < 20 && !P.bGaveUp)
        {
            P.bGaveUp = true;
            UE_LOG(LogTemp, Error, TEXT("ReedTest gave-up: jam p%d stuck at step %d"), Slot, P.Step);
        }

    // Walk there, try three times, then report at once if it worked or after allowing for the reply.
    auto Attempt = [&](const FVector& Where, double Reach, const TCHAR* Label, TFunctionRef<void()> Try, TFunctionRef<bool()> Result)
    {
        if (!P.bFlag)
        {
            if (!SmokeSteer(Where, Reach)) return;
            P.bFlag = true;
            P.Restart();
        }
        if (P.T < 1.2 && !Result() && P.Every(.4)) Try();
        if (P.T < 1.8 && !Result()) return;
        UE_LOG(LogTemp, Display, TEXT("ReedTest jam-%s p%d worked=%d instrument=%d away=%.0f"),
            Label, Slot, Result(), GetHeldInstrument() != nullptr, FVector::Dist2D(GetActorLocation(), Where));
        P.Next();
    };
    const FVector Here = GetActorLocation();

    if (Slot == 1)
    {
        switch (P.Step)
        {
        case 2: Attempt(Ball->GetActorLocation(), 120., TEXT("refused-ball"),
            [&] { Retrieve(); }, [&] { return Ball->GetHolder() == this; }); break;
        case 3: Attempt(Mat->GetActorLocation(), 120., TEXT("refused-mat"),
            [&] { ToggleMat(); }, [&] { return Mat->GetHolder() == this; }); break;
        case 4: Attempt(Here, 1., TEXT("refused-horn"),
            [&] { CallWyrm(); }, [&] { return HornPoseRemaining > 0.f || Wyrm->IsSummoned(); }); break;
        case 5: Attempt(Here, 1., TEXT("placed"),
            [&] { Interact(); }, [&] { return !GetHeldInstrument(); }); break;
        case 6: Attempt(Here, 1., TEXT("allowed-mat"),
            [&] { ToggleMat(); }, [&] { return Mat->GetHolder() == this; }); break;
        case 7:
            if (P.Due(.4)) ToggleMat(); // Put it back down, past the pause between actions.
            if (P.Due(1.)) UE_LOG(LogTemp, Display, TEXT("ReedTest jam-save-check"));
            if (P.T >= 4.) P.Next(); // Nothing durable until the harness has read the save.
            break;
        case 8: Attempt(Here, 1., TEXT("allowed-horn"),
            [&] { CallWyrm(); }, [&] { return HornPoseRemaining > 0.f || Wyrm->IsSummoned(); }); break;
        case 9: // Leave before the wyrm lands and offers a ride. The horn holds other actions for 2.4 seconds.
            if (SmokeSteer(Ball->GetActorLocation(), 100.) && P.T >= 2.6) P.Next();
            break;
        case 10: Attempt(Ball->GetActorLocation(), 120., TEXT("allowed-ball"),
            [&] { Retrieve(); }, [&] { return Ball->GetHolder() == this; }); break;
        default: P.Step = 20; break;
        }
        return;
    }

    switch (P.Step)
    {
    case 2: Attempt(Wyrm->GetActorLocation(), 240., TEXT("refused-mount"),
        [&] { ToggleMount(); }, [&] { return IsMounted(); }); break;
    case 3:
        if (P.Due(0))
        {
            P.Mark = Here;
            ReturnToClearing();
        }
        if (P.T < 1.) return;
        UE_LOG(LogTemp, Display, TEXT("ReedTest jam-returned holding=%d flute-held=%d from-spawn=%.0f flute-from-drop=%.0f"),
            GetHeldInstrument() != nullptr, Flute->GetHolder() != nullptr,
            FVector::Dist2D(Here, FVector(132, 120, 0)), FVector::Dist2D(Flute->GetActorLocation(), P.Mark));
        P.Next();
        break;
    case 4: Attempt(Wyrm->GetActorLocation(), 240., TEXT("allowed-mount"),
        [&] { ToggleMount(); }, [&] { return IsMounted(); }); break;
    case 5: Attempt(Here, 1., TEXT("dismounted"), [&] { Dismount(); }, [&] { return !IsMounted(); }); break;
    case 6: Attempt(Flute->GetActorLocation(), 100., TEXT("retaken"),
        [&] { Interact(); }, [&] { return GetHeldInstrument() == Flute; }); break;
    default:
        // Hold one note after another until the harness closes this client.
        P.Step = 20;
        if (P.Every(4.))
        {
            PressNote(false);
            if (P.Tries == 1) UE_LOG(LogTemp, Display, TEXT("ReedTest jam-leave-hold"));
        }
        break;
    }
}

// Only the opt-in network/split-screen smoke runner drives these same public input actions.
void AReedPlayer::SmokeStep()
{
    APlayerController* PC = GetController<APlayerController>();
    if (!PC || !IsLocallyControlled() || Slot == 0) return;
    TActorIterator<AReedBall> Balls(GetWorld());
    if (!Balls) return;
    AReedBall* Ball = *Balls;
    AReedPlayer* Holder = Cast<AReedPlayer>(Ball->GetHolder());
    const int32 Current = Holder ? Holder->Slot : 0;
    if (Current != LastHolder)
    {
        UE_LOG(LogTemp, Display, TEXT("ReedTest holder=%d"), Current);
        UE_LOG(LogTemp, Display, TEXT("ReedTest p%d holder=%d"), Slot, Current);
        LastHolder = Current;
    }
    if (!bSawFlight && !Current && Ball->GetActorLocation().Size2D() > 320.)
    {
        UE_LOG(LogTemp, Display, TEXT("ReedTest ball moved"));
        bSawFlight = true;
    }
    AReedCreature* Pip = nullptr;
    for (TActorIterator<AReedCreature> It(GetWorld()); It; ++It)
    {
        if (It->Slot == 1) Pip = *It;
        if (It->Slot < 1 || It->Slot > 2 || LastResponse[It->Slot - 1] == It->Reaction) continue;
        LastResponse[It->Slot - 1] = It->Reaction;
        UE_LOG(LogTemp, Display, TEXT("ReedTest p%d %s"), It->Slot, *It->Reaction);
    }

    if (Scenario.StartsWith(TEXT("feel-")) || Scenario.StartsWith(TEXT("jam-")) || Scenario == TEXT("zoom"))
    {
        if (Probe) return;
        Probe = MakeShared<FSmokeProbe>();
        Probe->Mode = Scenario;
        // MoveOnFoot reads the sprint key only without a scenario. These suites press real keys.
        if (Scenario == TEXT("feel-run")) Scenario.Reset();
        FWorldDelegates::OnWorldPostActorTick.AddWeakLambda(this, [this](UWorld* World, ELevelTick, float DeltaSeconds)
        {
            if (World == GetWorld()) SmokeFrame(DeltaSeconds);
        });
        return;
    }

    if (Scenario.StartsWith(TEXT("call-")))
    {
        for (TActorIterator<AReedWyrm> It(GetWorld()); It; ++It)
        {
            if (!bSawIncomingWyrm && It->IsSummoned() && It->GetActorLocation().Z > 120.)
            {
                bSawIncomingWyrm = true;
                UE_LOG(LogTemp, Display, TEXT("ReedTest incoming wyrm=%d"), It->Slot);
            }
        }
        if (Scenario == TEXT("call-watch")) return;
        ++Samples;
        if (Samples == 24 || Samples == 25) CallWyrm();
        if (Scenario == TEXT("call-walk"))
        {
            if (Samples == 29)
            {
                SmokeMovePoint = GetActorLocation() + FVector(0, -850, 0);
                bHasSmokeMovePoint = true;
            }
            if (Samples == 94 && !MountedWyrm)
                UE_LOG(LogTemp, Display, TEXT("ReedTest horn-left p%d"), Slot);
        }
        else if (MountedWyrm)
        {
            if (++PhaseTicks == 1)
            {
                UE_LOG(LogTemp, Display, TEXT("ReedTest horn-mounted p%d wyrm=%d"), Slot, MountedWyrm->Slot);
            }
            if (PhaseTicks == 6) CallWyrm();
            if (PhaseTicks == 12) Dismount();
        }
        else if (PhaseTicks >= 12)
        {
            PhaseTicks = 0;
            UE_LOG(LogTemp, Display, TEXT("ReedTest horn-dismounted p%d"), Slot);
        }
        return;
    }

    if (Scenario.StartsWith(TEXT("basket-")))
    {
        TActorIterator<AReedBasket> It(GetWorld());
        if (!It) return;
        const EReedBasketStage Stage = It->GetStage();
        if (LastBasketStage != static_cast<int32>(Stage))
        {
            LastBasketStage = static_cast<int32>(Stage);
            UE_LOG(LogTemp, Display, TEXT("ReedTest basket=%s"), *UEnum::GetValueAsString(Stage));
        }

        const bool bSolo = Scenario == TEXT("basket-solo");
        const bool bGather = Stage == EReedBasketStage::Empty && (bSolo || Scenario == TEXT("basket-gather"));
        const bool bWeave = Stage == EReedBasketStage::Gathered && (bSolo || Scenario == TEXT("basket-weave"));
        bHasSmokeMovePoint = bGather || bWeave;
        if (bHasSmokeMovePoint)
        {
            SmokeMovePoint = bGather ? FVector(1580, -420, 0) : It->GetActorLocation();
            if (FVector::Dist2D(GetActorLocation(), SmokeMovePoint) <= 165.0 && ++PhaseTicks % 4 == 0)
            {
                Interact();
                if (!It->IsConnected() && !It->IsOffline())
                {
                    UE_LOG(LogTemp, Display, TEXT("ReedTest basket-paused"));
                }
            }
        }
        else if (Stage == EReedBasketStage::Woven && Scenario == TEXT("basket-kick"))
        {
            PC->SetControlRotation((It->GetActorLocation() - Ball->GetActorLocation()).Rotation());
            if (++Samples == 8) Kick();
            if (Samples == 38) UE_LOG(LogTemp, Display, TEXT("ReedTest kick-finished"));
        }
        else if (Stage >= EReedBasketStage::Woven &&
            (bSolo || Scenario == TEXT("basket-toss") || Scenario == TEXT("basket-miss")))
        {
            if (Current == Slot)
            {
                SmokeMoveTarget.Reset();
                const double Yaw = (It->GetActorLocation() - GetActorLocation()).Rotation().Yaw;
                PC->SetControlRotation(FRotator(0, Yaw + (Scenario == TEXT("basket-miss") ? 45 : 0), 0));
                if (++Samples == 9) ThrowBall();
            }
            else if (Samples == 0)
            {
                SmokeMoveTarget = Ball;
                if (FVector::Dist2D(GetActorLocation(), Ball->GetActorLocation()) < 185.) Interact();
            }
            else if (++Samples == 40)
            {
                UE_LOG(LogTemp, Display, TEXT("ReedTest toss-finished"));
            }
        }
        return;
    }

    if (Scenario == TEXT("locomotion"))
    {
        switch (SmokePhase)
        {
        case ESmokePhase::WaitPlayers:
            SetSprinting(true);
            SmokeMovePoint = GetActorLocation() + FVector(0.0, -900.0, 0.0);
            bHasSmokeMovePoint = true;
            SmokePhase = ESmokePhase::LocoSprint;
            PhaseTicks = 0;
            break;
        case ESmokePhase::LocoSprint:
            ++PhaseTicks;
            if (GetVelocity().Size2D() >= 600.f)
            {
                UE_LOG(LogTemp, Display, TEXT("ReedTest sprint-speed-ok"));
                bHasSmokeMovePoint = false;
                SetSprinting(false);
                Jump();
                SmokePhase = ESmokePhase::LocoJump;
                PhaseTicks = 0;
                bSawFlight = false;
            }
            break;
        case ESmokePhase::LocoJump:
            ++PhaseTicks;
            if (GetCharacterMovement()->IsFalling())
            {
                bSawFlight = true;
            }
            else if (bSawFlight && GetCharacterMovement()->IsMovingOnGround())
            {
                UE_LOG(LogTemp, Display, TEXT("ReedTest jump-land-ok"));
                ReturnToClearing();
                SmokePhase = ESmokePhase::LocoReturn;
                PhaseTicks = 0;
            }
            break;
        case ESmokePhase::LocoReturn:
            ++PhaseTicks;
            if (FVector::Dist2D(GetActorLocation(), FVector(-132.0, -120.0, 100.0)) <= 120.0)
            {
                UE_LOG(LogTemp, Display, TEXT("ReedTest returned-to-clearing"));
                SmokePhase = ESmokePhase::Done;
            }
            break;
        default:
            bHasSmokeMovePoint = false;
            SmokeMoveTarget.Reset();
            break;
        }
        return;
    }

    if (Scenario == TEXT("windriding"))
    {
        if (WindActionCooldown > 0) --WindActionCooldown;
        const FVector WyrmHome(-220.0, -1100.0, 0.0);
        const FVector ThermalCenter(-900.0, -1500.0, 0.0);

        switch (SmokePhase)
        {
        case ESmokePhase::WaitPlayers:
            SmokePhase = ESmokePhase::WindWalkWyrm;
            PhaseTicks = 0;
            WindActionCooldown = 0;
            break;
        case ESmokePhase::WindWalkWyrm:
            if (MountedWyrm)
            {
                bHasSmokeMovePoint = false;
                UE_LOG(LogTemp, Display, TEXT("ReedTest wyrm-mounted"));
                SmokePhase = ESmokePhase::WindLaunch;
                PhaseTicks = 0;
                WindActionCooldown = 0;
            }
            else
            {
                FVector WyrmPos = WyrmHome;
                for (TActorIterator<AReedWyrm> It(GetWorld()); It; ++It)
                {
                    if (It->Slot == 1)
                    {
                        WyrmPos = It->GetActorLocation();
                        break;
                    }
                }
                bHasSmokeMovePoint = true;
                SmokeMovePoint = WyrmPos;
                if (FVector::Dist2D(GetActorLocation(), WyrmPos) <= 260.0 && (PhaseTicks % 3 == 0))
                {
                    Interact();
                }
                ++PhaseTicks;
            }
            break;
        case ESmokePhase::WindLaunch:
            bHasSmokeMovePoint = false;
            if (GetActorLocation().Z >= 500.0)
            {
                UE_LOG(LogTemp, Display, TEXT("ReedTest wyrm-launched"));
                SmokePhase = ESmokePhase::WindDive;
                PhaseTicks = 0;
                WindActionCooldown = 0;
            }
            else
            {
                const FRotator Cur = PC->GetControlRotation();
                PC->SetControlRotation(FRotator(18.f, Cur.Yaw, 0.f));
                if (WindActionCooldown <= 0 && Vigor >= 1.f)
                {
                    Wingbeat();
                    WindActionCooldown = 6;
                }
                ++PhaseTicks;
            }
            break;
        case ESmokePhase::WindDive:
            bHasSmokeMovePoint = false;
            if (FlightSpeed >= 1350.f && bTailwind)
            {
                UE_LOG(LogTemp, Display, TEXT("ReedTest wyrm-tailwind"));
                SmokePhase = ESmokePhase::WindThermal;
                PhaseTicks = 0;
                bInSmokeThermal = false;
                ThermalStartZ = 0.0;
                WindActionCooldown = 0;
            }
            else
            {
                const float DivePitch = GetActorLocation().Z < 450.0 ? -12.f : -42.f;
                PC->SetControlRotation(FRotator(DivePitch, -90.f, 0.f));
                if (GetActorLocation().Z < 450.0 && WindActionCooldown <= 0 && Vigor >= 1.f)
                {
                    Wingbeat();
                    WindActionCooldown = 6;
                }
                else if (PhaseTicks >= 20 && WindActionCooldown <= 0 && Vigor >= 1.f)
                {
                    GustSurge();
                    WindActionCooldown = 6;
                }
                ++PhaseTicks;
            }
            break;
        case ESmokePhase::WindThermal:
        {
            bHasSmokeMovePoint = false;
            const FReedWind Wind = AReedClearing::WindAt(GetActorLocation());
            const FVector ToCenter = ThermalCenter - GetActorLocation();
            const double Dist2D = ToCenter.Size2D();
            if (!bInSmokeThermal)
            {
                const float Pitch = GetActorLocation().Z < 300.0 ? 18.f
                    : (GetActorLocation().Z > 1500.0 ? -15.f : 0.f);
                PC->SetControlRotation(FRotator(Pitch, ToCenter.Rotation().Yaw, 0.f));
                if (GetActorLocation().Z < 240.0 && WindActionCooldown <= 0 && Vigor >= 1.f)
                {
                    Wingbeat();
                    WindActionCooldown = 6;
                }
                if (Wind.bInThermal)
                {
                    bInSmokeThermal = true;
                    ThermalStartZ = GetActorLocation().Z;
                }
            }
            else
            {
                const float TargetYaw = Dist2D > 160.0
                    ? ToCenter.Rotation().Yaw
                    : static_cast<float>(ToCenter.Rotation().Yaw + 85.0);
                PC->SetControlRotation(FRotator(8.f, TargetYaw, 0.f));
                if (GetActorLocation().Z - ThermalStartZ >= 120.0)
                {
                    UE_LOG(LogTemp, Display, TEXT("ReedTest wyrm-thermal-lift"));
                    SmokePhase = ESmokePhase::WindSurge;
                    PhaseTicks = 0;
                    WindActionCooldown = 0;
                }
            }
            ++PhaseTicks;
            break;
        }
        case ESmokePhase::WindSurge:
            bHasSmokeMovePoint = false;
            if (FlightSpeed >= 1400.f)
            {
                UE_LOG(LogTemp, Display, TEXT("ReedTest wyrm-gust-surge"));
                if (MountedWyrm)
                {
                    UE_LOG(LogTemp, Display, TEXT("ReedTest wyrm-dash-quirk=%s"),
                        MountedWyrm->GetProfile().DashQuirk == EReedDashQuirk::AeroBarrelRoll
                            ? TEXT("aero-barrel-roll") : TEXT("barrel-roll"));
                }
                SmokePhase = ESmokePhase::WindAutoLand;
                PhaseTicks = 0;
                WindActionCooldown = 0;
            }
            else
            {
                const FRotator Cur = PC->GetControlRotation();
                PC->SetControlRotation(FRotator(0.f, Cur.Yaw, 0.f));
                if (Vigor >= 1.f && WindActionCooldown <= 0)
                {
                    GustSurge();
                    WindActionCooldown = 5;
                }
                ++PhaseTicks;
            }
            break;
        case ESmokePhase::WindAutoLand:
            bHasSmokeMovePoint = false;
            // Steer gently south (+Y) away from northern thermals and give zero lift/dive input.
            PC->SetControlRotation(FRotator(0.f, 90.f, 0.f));
            // FlightSpeed drops below 360 only when Tick flares to a perched landing on ground/cliff.
            if (FlightSpeed < 10.f)
            {
                UE_LOG(LogTemp, Display, TEXT("ReedTest wyrm-auto-landed"));
                SmokePhase = ESmokePhase::WindDismount;
                PhaseTicks = 0;
                WindActionCooldown = 0;
            }
            ++PhaseTicks;
            break;
        case ESmokePhase::WindDismount:
            bHasSmokeMovePoint = false;
            if (MountedWyrm)
            {
                if (WindActionCooldown <= 0)
                {
                    Dismount();
                    WindActionCooldown = 4;
                }
            }
            else if (!GetCharacterMovement()->IsFalling())
            {
                UE_LOG(LogTemp, Display, TEXT("ReedTest wyrm-dismounted"));
                SmokePhase = ESmokePhase::Done;
            }
            ++PhaseTicks;
            break;
        default:
            bHasSmokeMovePoint = false;
            SmokeMoveTarget.Reset();
            break;
        }
        return;
    }

    if (Scenario == TEXT("current-sense"))
    {
        switch (SmokePhase)
        {
        case ESmokePhase::WaitPlayers:
            SmokePhase = ESmokePhase::CurrentSenseJump;
            PhaseTicks = 0;
            break;
        case ESmokePhase::CurrentSenseJump:
            if (GetCharacterMovement()->IsFalling())
            {
                UE_LOG(LogTemp, Display, TEXT("ReedTest jumped"));
                SmokePhase = ESmokePhase::CurrentSenseFetchBall;
                PhaseTicks = 0;
            }
            else if (PhaseTicks++ % 3 == 0)
            {
                Jump();
            }
            break;
        case ESmokePhase::CurrentSenseFetchBall:
            if (Current == Slot)
            {
                bHasSmokeMovePoint = false;
                SmokePhase = ESmokePhase::CurrentSenseThrowInShallows;
                PhaseTicks = 0;
            }
            else
            {
                bHasSmokeMovePoint = true;
                SmokeMovePoint = Ball->GetActorLocation();
                if (Current == 0 && FVector::Dist(GetActorLocation(), Ball->GetActorLocation()) <= 185.0 &&
                    (PhaseTicks % 3 == 0))
                {
                    Retrieve();
                }
                ++PhaseTicks;
            }
            break;
        case ESmokePhase::CurrentSenseThrowInShallows:
            if (Current == 0)
            {
                bHasSmokeMovePoint = false;
                SmokePhase = ESmokePhase::CurrentSenseWaitLearned;
                PhaseTicks = 0;
            }
            else
            {
                const FVector ThrowFrom(1500.0, 0.0, 0.0);
                if (PhaseTicks > 0 || FVector::Dist2D(GetActorLocation(), ThrowFrom) <= 80.0)
                {
                    bHasSmokeMovePoint = false;
                    PC->SetControlRotation(FRotator(-15.f, 0.f, 0.f));
                    if (PhaseTicks >= 6 && (PhaseTicks - 6) % 3 == 0)
                    {
                        ThrowBall();
                    }
                    ++PhaseTicks;
                }
                else
                {
                    bHasSmokeMovePoint = true;
                    SmokeMovePoint = ThrowFrom;
                }
            }
            break;
        case ESmokePhase::CurrentSenseWaitLearned:
            bHasSmokeMovePoint = false;
            if (Pip && Pip->bHasCurrentSense)
            {
                UE_LOG(LogTemp, Display, TEXT("ReedTest current-sense-learned"));
                SmokePhase = ESmokePhase::Done;
            }
            break;
        default:
            bHasSmokeMovePoint = false;
            SmokeMoveTarget.Reset();
            break;
        }
        return;
    }

    if (Scenario == TEXT("current-use"))
    {
        const FVector TargetForagePos(1580.0, -420.0, 0.0);
        AReedForage* TargetForage = nullptr;
        double BestForageDist = TNumericLimits<double>::Max();
        for (TActorIterator<AReedForage> It(GetWorld()); It; ++It)
        {
            const double Dist = FVector::Dist2D(It->GetActorLocation(), TargetForagePos);
            if (Dist < BestForageDist)
            {
                BestForageDist = Dist;
                TargetForage = *It;
            }
        }
        switch (SmokePhase)
        {
        case ESmokePhase::WaitPlayers:
            SmokePhase = ESmokePhase::CurrentUseWalkFord;
            PhaseTicks = 0;
            break;
        case ESmokePhase::CurrentUseWalkFord:
            bHasSmokeMovePoint = true;
            SmokeMovePoint = FVector(1620.0, 0.0, 0.0);
            if (Pip && Pip->Reaction == TEXT("guide") && GetCharacterMovement()->MaxWalkSpeed >= 440.f)
            {
                bHasSmokeMovePoint = false;
                UE_LOG(LogTemp, Display, TEXT("ReedTest ford-crossing"));
                SmokePhase = ESmokePhase::CurrentUseGatherForage;
                PhaseTicks = 0;
            }
            break;
        case ESmokePhase::CurrentUseGatherForage:
            if (TargetForage && !TargetForage->bAvailable)
            {
                bHasSmokeMovePoint = false;
                UE_LOG(LogTemp, Display, TEXT("ReedTest forage-gathered"));
                SmokePhase = ESmokePhase::CurrentUseWaitSurgeWarn;
                PhaseTicks = 0;
            }
            else
            {
                bHasSmokeMovePoint = true;
                SmokeMovePoint = TargetForage ? TargetForage->GetActorLocation() : TargetForagePos;
                if (FVector::Dist2D(GetActorLocation(), SmokeMovePoint) <= 180.0 && (PhaseTicks % 3 == 0))
                {
                    Retrieve();
                }
                ++PhaseTicks;
            }
            break;
        case ESmokePhase::CurrentUseWaitSurgeWarn:
            bHasSmokeMovePoint = true;
            SmokeMovePoint = FVector(1500.0, -100.0, 0.0);
            if (Pip && Pip->Reaction == TEXT("warn"))
            {
                bHasSmokeMovePoint = false;
                UE_LOG(LogTemp, Display, TEXT("ReedTest surge-warn"));
                SmokePhase = ESmokePhase::Done;
            }
            break;
        default:
            bHasSmokeMovePoint = false;
            SmokeMoveTarget.Reset();
            break;
        }
        return;
    }

    if (Scenario == TEXT("surfaces"))
    {
        AReedMat* HeldMat = nullptr;
        for (TActorIterator<AReedMat> It(GetWorld()); It; ++It)
        {
            if (It->GetHolder() == this)
            {
                HeldMat = *It;
                break;
            }
        }
        switch (SmokePhase)
        {
        case ESmokePhase::WaitPlayers:
            SmokePhase = ESmokePhase::SurfaceWalkClay;
            PhaseTicks = 0;
            break;
        case ESmokePhase::SurfaceWalkClay:
            bHasSmokeMovePoint = true;
            SmokeMovePoint = FVector(1080.0, 0.0, 0.0);
            if (AReedClearing::SurfaceAt(GetWorld(), GetActorLocation()) == EReedSurface::Clay &&
                GetCharacterMovement()->GroundFriction < 1.0f)
            {
                UE_LOG(LogTemp, Display, TEXT("ReedTest surface=clay"));
                SmokePhase = ESmokePhase::SurfacePickupMat;
                PhaseTicks = 0;
            }
            break;
        case ESmokePhase::SurfacePickupMat:
            if (HeldMat)
            {
                bHasSmokeMovePoint = false;
                UE_LOG(LogTemp, Display, TEXT("ReedTest mat-held"));
                SmokePhase = ESmokePhase::SurfaceCarryMatToClay;
                PhaseTicks = 0;
            }
            else
            {
                AReedMat* NearestMat = nullptr;
                double BestDist = TNumericLimits<double>::Max();
                for (TActorIterator<AReedMat> It(GetWorld()); It; ++It)
                {
                    if (It->GetHolder()) continue;
                    const double Dist = FVector::Dist2D(GetActorLocation(), It->GetActorLocation());
                    if (Dist < BestDist)
                    {
                        BestDist = Dist;
                        NearestMat = *It;
                    }
                }
                if (NearestMat)
                {
                    bHasSmokeMovePoint = true;
                    SmokeMovePoint = NearestMat->GetActorLocation();
                    if (BestDist <= 200.0 && (PhaseTicks++ % 3 == 0))
                    {
                        ToggleMat();
                    }
                }
            }
            break;
        case ESmokePhase::SurfaceCarryMatToClay:
            if (!HeldMat)
            {
                bHasSmokeMovePoint = false;
                UE_LOG(LogTemp, Display, TEXT("ReedTest mat-placed"));
                SmokePhase = ESmokePhase::SurfaceWalkOntoMat;
                PhaseTicks = 0;
            }
            else if (PhaseTicks > 0 || FVector::Dist2D(GetActorLocation(), FVector(1020.0, 0.0, 0.0)) <= 80.0)
            {
                bHasSmokeMovePoint = false;
                PC->SetControlRotation(FRotator(0.f, 0.f, 0.f));
                if (PhaseTicks >= 2 && (PhaseTicks - 2) % 3 == 0)
                {
                    PlacedMat = HeldMat;
                    ToggleMat();
                }
                ++PhaseTicks;
            }
            else
            {
                bHasSmokeMovePoint = true;
                SmokeMovePoint = FVector(1020.0, 0.0, 0.0);
            }
            break;
        case ESmokePhase::SurfaceWalkOntoMat:
            if (!PlacedMat.IsValid()) break;
            bHasSmokeMovePoint = true;
            SmokeMovePoint = PlacedMat->GetActorLocation();
            if (AReedClearing::SurfaceAt(GetWorld(), GetActorLocation()) == EReedSurface::Mat &&
                GetCharacterMovement()->GroundFriction >= 7.5f)
            {
                bHasSmokeMovePoint = false;
                UE_LOG(LogTemp, Display, TEXT("ReedTest surface=mat"));
                SmokePhase = ESmokePhase::SurfaceFetchBallForMat;
                PhaseTicks = 0;
            }
            break;
        case ESmokePhase::SurfaceFetchBallForMat:
            if (Current == Slot)
            {
                bHasSmokeMovePoint = false;
                SmokePhase = ESmokePhase::SurfaceAimThrowToMat;
                PhaseTicks = 0;
            }
            else
            {
                bHasSmokeMovePoint = true;
                SmokeMovePoint = Ball->GetActorLocation();
                if (Current == 0 && FVector::Dist(GetActorLocation(), Ball->GetActorLocation()) <= 185.0 &&
                    (PhaseTicks % 3 == 0))
                {
                    Retrieve();
                }
                ++PhaseTicks;
            }
            break;
        case ESmokePhase::SurfaceAimThrowToMat:
            if (!PlacedMat.IsValid()) break;
            if (Current == 0)
            {
                bHasSmokeMovePoint = false;
                SmokePhase = ESmokePhase::SurfaceWatchMatCatch;
                PhaseTicks = 0;
            }
            else
            {
                const FVector PlacedMatLoc = PlacedMat->GetActorLocation();
                const FVector ThrowFrom(PlacedMatLoc.X - 520.0, PlacedMatLoc.Y, 0.0);
                if (PhaseTicks > 0 || FVector::Dist2D(GetActorLocation(), ThrowFrom) <= 80.0)
                {
                    bHasSmokeMovePoint = false;
                    const FVector Delta = PlacedMatLoc - GetActorLocation();
                    PC->SetControlRotation(FRotator(-15.f, Delta.Rotation().Yaw, 0.f));
                    if (PhaseTicks >= 6 && (PhaseTicks - 6) % 3 == 0)
                    {
                        ThrowBall();
                    }
                    ++PhaseTicks;
                }
                else
                {
                    bHasSmokeMovePoint = true;
                    SmokeMovePoint = ThrowFrom;
                }
            }
            break;
        case ESmokePhase::SurfaceWatchMatCatch:
            bHasSmokeMovePoint = false;
            if (Current == 0 && Ball->CurrentSurface == EReedSurface::Mat)
            {
                UE_LOG(LogTemp, Display, TEXT("ReedTest mat-caught-ball"));
                SmokePhase = ESmokePhase::SurfaceFetchBallForShallows;
                PhaseTicks = 0;
            }
            break;
        case ESmokePhase::SurfaceFetchBallForShallows:
            if (Current == Slot)
            {
                bHasSmokeMovePoint = false;
                SmokePhase = ESmokePhase::SurfaceCarryBallToShallows;
                PhaseTicks = 0;
            }
            else
            {
                bHasSmokeMovePoint = true;
                SmokeMovePoint = Ball->GetActorLocation();
                if (Current == 0 && FVector::Dist(GetActorLocation(), Ball->GetActorLocation()) <= 185.0 &&
                    (PhaseTicks % 3 == 0))
                {
                    Retrieve();
                }
                ++PhaseTicks;
            }
            break;
        case ESmokePhase::SurfaceCarryBallToShallows:
            if (Current == 0)
            {
                bHasSmokeMovePoint = false;
                bSawShallows = false;
                ShallowsStartY = 0.0;
                SmokePhase = ESmokePhase::SurfaceWatchShallowsDrift;
                PhaseTicks = 0;
            }
            else
            {
                const FVector ThrowFrom(1080.0, 240.0, 0.0);
                if (PhaseTicks > 0 || FVector::Dist2D(GetActorLocation(), ThrowFrom) <= 80.0)
                {
                    bHasSmokeMovePoint = false;
                    PC->SetControlRotation(FRotator(-15.f, 0.f, 0.f));
                    if (PhaseTicks >= 6 && (PhaseTicks - 6) % 3 == 0)
                    {
                        ThrowBall();
                    }
                    ++PhaseTicks;
                }
                else
                {
                    bHasSmokeMovePoint = true;
                    SmokeMovePoint = ThrowFrom;
                }
            }
            break;
        case ESmokePhase::SurfaceWatchShallowsDrift:
            bHasSmokeMovePoint = false;
            if (!bSawShallows && Current == 0 && Ball->CurrentSurface == EReedSurface::Shallows)
            {
                ShallowsStartY = Ball->GetActorLocation().Y;
                bSawShallows = true;
            }
            else if (bSawShallows && Ball->GetActorLocation().Y - ShallowsStartY >= 40.0)
            {
                UE_LOG(LogTemp, Display, TEXT("ReedTest shallows-drift"));
                SmokePhase = ESmokePhase::Done;
            }
            break;
        default:
            bHasSmokeMovePoint = false;
            SmokeMoveTarget.Reset();
            break;
        }
        return;
    }

    const bool bContest = Scenario == TEXT("contest");
    const bool bSplit = Scenario == TEXT("split");
    if (bContest || bSplit)
    {
        int32 Players = 0;
        AReedPlayer* Partner = nullptr;
        for (TActorIterator<AReedPlayer> It(GetWorld()); It; ++It)
        {
            ++Players;
            if (*It != this) Partner = *It;
        }
        const int32 PartnerSlot = Slot == 1 ? 2 : 1;
        auto AimAtPartner = [&]()
        {
            if (Partner)
            {
                const FVector Delta = Partner->GetActorLocation() - GetActorLocation();
                PC->SetControlRotation(FRotator(-15.f, Delta.Rotation().Yaw, 0.f));
            }
        };

        switch (SmokePhase)
        {
        case ESmokePhase::WaitPlayers:
            if (Players >= 2)
            {
                SmokePhase = ESmokePhase::Contest;
                PhaseTicks = 0;
            }
            break;
        case ESmokePhase::Contest:
            ++PhaseTicks;
            if (Current != 0)
            {
                PhaseTicks = 0;
                SmokePhase = Current == Slot ? ESmokePhase::HoldToThrowFirst : ESmokePhase::WaitFirstPass;
            }
            else if (PhaseTicks >= 6 && (PhaseTicks - 6) % 3 == 0)
            {
                Retrieve();
            }
            break;
        case ESmokePhase::HoldToThrowFirst:
            ++PhaseTicks;
            if (Current == 0)
            {
                SmokePhase = ESmokePhase::WaitPartnerReturn;
                PhaseTicks = 0;
                bSawPartnerHold = false;
            }
            else if (Current != Slot)
            {
                SmokePhase = ESmokePhase::WaitFirstPass;
                PhaseTicks = 0;
            }
            else
            {
                AimAtPartner();
                if (PhaseTicks >= 6 && (PhaseTicks - 6) % 3 == 0) ThrowBall();
            }
            break;
        case ESmokePhase::WaitFirstPass:
            if (Current == 0)
            {
                SmokePhase = ESmokePhase::ChaseAndReturn;
                PhaseTicks = 0;
            }
            break;
        case ESmokePhase::ChaseAndReturn:
            ++PhaseTicks;
            if (Current == Slot)
            {
                SmokeMoveTarget.Reset();
                SmokePhase = ESmokePhase::HoldToThrowReturn;
                PhaseTicks = 0;
            }
            else
            {
                SmokeMoveTarget = Ball;
                if (Current == 0 && PhaseTicks >= 4 &&
                    FVector::Dist(GetActorLocation(), Ball->GetActorLocation()) <= 185.0 &&
                    (PhaseTicks % 3 == 0))
                {
                    Retrieve();
                }
            }
            break;
        case ESmokePhase::HoldToThrowReturn:
            ++PhaseTicks;
            if (Current == 0)
            {
                UE_LOG(LogTemp, Display, TEXT("ReedTest p%d pass-complete"), Slot);
                PhaseTicks = 0;
                bGrabbedForDrop = false;
                if (bSplit)
                {
                    SmokePhase = Slot == 2 ? ESmokePhase::SplitGuestGrabForDrop : ESmokePhase::SplitWaitGuestDrop;
                }
                else
                {
                    SmokePhase = ESmokePhase::Done;
                }
            }
            else if (Current == Slot)
            {
                AimAtPartner();
                if (PhaseTicks >= 6 && (PhaseTicks - 6) % 3 == 0) ThrowBall();
            }
            break;
        case ESmokePhase::WaitPartnerReturn:
            if (Current == PartnerSlot)
            {
                bSawPartnerHold = true;
            }
            else if (bSawPartnerHold && Current == 0)
            {
                UE_LOG(LogTemp, Display, TEXT("ReedTest p%d pass-complete"), Slot);
                PhaseTicks = 0;
                bGrabbedForDrop = false;
                if (bSplit)
                {
                    SmokePhase = Slot == 2 ? ESmokePhase::SplitGuestGrabForDrop : ESmokePhase::SplitWaitGuestDrop;
                }
                else
                {
                    SmokePhase = ESmokePhase::Done;
                }
            }
            break;
        case ESmokePhase::SplitGuestGrabForDrop:
            ++PhaseTicks;
            if (Current == Slot)
            {
                SmokeMoveTarget.Reset();
                if (!bGrabbedForDrop)
                {
                    bGrabbedForDrop = true;
                    PhaseTicks = 0;
                }
                else if (PhaseTicks >= 5)
                {
                    UE_LOG(LogTemp, Display, TEXT("ReedTest split-guest-removed"));
                    UGameplayStatics::RemovePlayer(PC, true);
                    return;
                }
            }
            else
            {
                SmokeMoveTarget = Ball;
                if (Current == 0 && PhaseTicks >= 5 &&
                    FVector::Dist(GetActorLocation(), Ball->GetActorLocation()) <= 185.0 &&
                    (PhaseTicks % 3 == 0))
                {
                    Retrieve();
                }
            }
            break;
        case ESmokePhase::SplitWaitGuestDrop:
            ++PhaseTicks;
            if (UGameInstance* GI = GetGameInstance(); GI && GI->GetNumLocalPlayers() < 2)
            {
                if (Current == Slot)
                {
                    SmokeMoveTarget.Reset();
                    UE_LOG(LogTemp, Display, TEXT("ReedTest p1 recovered-after-drop"));
                    SmokePhase = ESmokePhase::Done;
                }
                else if (Current == 0)
                {
                    SmokeMoveTarget = Ball;
                    if (FVector::Dist(GetActorLocation(), Ball->GetActorLocation()) <= 185.0 &&
                        (PhaseTicks % 3 == 0))
                    {
                        Retrieve();
                    }
                }
            }
            break;
        case ESmokePhase::Done:
            SmokeMoveTarget.Reset();
            break;
        }
        return;
    }

    if (Scenario == TEXT("pip-cancel"))
    {
        int32 Players = 0;
        AReedPlayer* Partner = nullptr;
        for (TActorIterator<AReedPlayer> It(GetWorld()); It; ++It)
        {
            ++Players;
            if (*It != this) Partner = *It;
        }
        if (Players < 2) return;
        ++Samples;
        if (Slot == 1)
        {
            if (Samples < 8 && Partner)
            {
                const FVector Delta = Partner->GetActorLocation() - GetActorLocation();
                PC->SetControlRotation(FRotator(0.f, Delta.Rotation().Yaw, 0.f));
            }
            if (Samples == 8) Kick();
        }
        else if (Slot == 2 && Pip)
        {
            if (!bLoggedCancelVerified && Current == 0 &&
                (Pip->Reaction == TEXT("chase") || Pip->Reaction == TEXT("crouch")))
            {
                SmokeMoveTarget = Ball;
            }
            if (!bSawPipCrouch && Pip->Reaction == TEXT("crouch"))
            {
                bSawPipCrouch = true;
            }
            if (bSawPipCrouch)
            {
                if (Current == 0)
                {
                    Retrieve();
                }
                else if (Current == Slot && !bLoggedCancelVerified)
                {
                    SmokeMoveTarget.Reset();
                    if (++CancelVerifyTicks >= 8)
                    {
                        UE_LOG(LogTemp, Display, TEXT("ReedTest pip-cancel-verified"));
                        bLoggedCancelVerified = true;
                    }
                }
            }
        }
        return;
    }

    if (Scenario == TEXT("throw"))
    {
        int32 Players = 0;
        for (TActorIterator<AReedPlayer> It(GetWorld()); It; ++It) ++Players;
        if (Players < 2) return;
    }
    if (++Samples == 8)
    {
        if (Scenario == TEXT("capture")) PC->ConsoleCommand(TEXT("HighResShot 1"));
        if (Scenario == TEXT("kick") || Scenario == TEXT("pip-tap")) Kick();
        if (Scenario == TEXT("hold") || Scenario == TEXT("throw")) Retrieve();
    }
    if (Scenario == TEXT("throw") && Samples == 20) ThrowBall();
    if (Scenario == TEXT("pip-tap") && Samples >= 8 && Pip)
    {
        if (!bSawPipTap)
        {
            if (Pip->Reaction == TEXT("chase") || Pip->Reaction == TEXT("crouch"))
            {
                MaxDistBeforeTap = FMath::Max(MaxDistBeforeTap, FVector::Dist2D(GetActorLocation(), Ball->GetActorLocation()));
            }
            else if (Pip->Reaction == TEXT("tap"))
            {
                bSawPipTap = true;
            }
        }
        else
        {
            const double CurrentDist = FVector::Dist2D(GetActorLocation(), Ball->GetActorLocation());
            if (!bLoggedTapReturn && MaxDistBeforeTap - CurrentDist >= 150.0)
            {
                UE_LOG(LogTemp, Display, TEXT("ReedTest pip-tap-returned"));
                bLoggedTapReturn = true;
            }
            if (bLoggedTapReturn && !bLoggedTapSettled)
            {
                if (Pip->Reaction == TEXT("idle"))
                {
                    if (++TapSettleTicks >= 10)
                    {
                        UE_LOG(LogTemp, Display, TEXT("ReedTest pip-tap-settled"));
                        bLoggedTapSettled = true;
                    }
                }
                else
                {
                    TapSettleTicks = 0;
                }
            }
        }
    }
}
#endif
