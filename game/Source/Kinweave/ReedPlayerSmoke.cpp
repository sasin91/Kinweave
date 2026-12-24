#include "ReedPlayer.h"

#include "Camera/CameraComponent.h"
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
#include "ReedForage.h"
#include "ReedMat.h"
#include "ReedWyrm.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"
#include "ReedGameMode.h"
#include "ReedShapes.h"

#if WITH_EDITOR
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
