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

AReedPlayer::AReedPlayer()
{
    bReplicates = true;
    bUseControllerRotationYaw = true;
    PrimaryActorTick.bCanEverTick = true;
    GetCharacterMovement()->MaxWalkSpeed = 460.f;
    GetCharacterMovement()->JumpZVelocity = 440.f;
    GetCharacterMovement()->AirControl = 0.35f;
    GetCharacterMovement()->bEnablePhysicsInteraction = false;

    CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm"));
    CameraArm->SetupAttachment(GetRootComponent());
    CameraArm->TargetArmLength = 395.f;
    CameraArm->TargetOffset = FVector(0, 0, 185);
    CameraArm->SocketOffset = FVector(0, 120, 0);
    CameraArm->bUsePawnControlRotation = true;
    ViewCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("View"));
    ViewCamera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
    ViewCamera->SetRelativeRotation(FRotator(-20, 0, 0));

    RiderBody = CreateDefaultSubobject<USceneComponent>(TEXT("RiderBody"));
    RiderBody->SetupAttachment(GetRootComponent());

    ChestPivot = CreateDefaultSubobject<USceneComponent>(TEXT("ChestPivot"));
    ChestPivot->SetupAttachment(RiderBody);
    ChestPivot->SetRelativeLocation(FVector(0.0, 0.0, 6.0));

    HeadPivot = CreateDefaultSubobject<USceneComponent>(TEXT("HeadPivot"));
    HeadPivot->SetupAttachment(ChestPivot);
    HeadPivot->SetRelativeLocation(FVector(0.0, 0.0, 35.0));

    Horn = CreateDefaultSubobject<USceneComponent>(TEXT("CallingHorn"));
    Horn->SetupAttachment(HeadPivot);
    Horn->SetRelativeLocation(FVector(13, 0, 7));
    static ConstructorHelpers::FObjectFinder<USoundWave> Call(TEXT("/Game/Audio/SW_WyrmCall.SW_WyrmCall"));
    HornCall = CreateDefaultSubobject<UAudioComponent>(TEXT("HornCall"));
    HornCall->SetupAttachment(HeadPivot);
    HornCall->bAutoActivate = false;
    HornCall->SetSound(Call.Object);
    HornCall->SetVolumeMultiplier(.48f);
    FSoundAttenuationSettings Range;
    Range.AttenuationShapeExtents.X = 650.f;
    Range.FalloffDistance = 6500.f;
    HornCall->SetAttenuationOverrides(Range);

    CloakPivot = CreateDefaultSubobject<USceneComponent>(TEXT("CloakPivot"));
    CloakPivot->SetupAttachment(ChestPivot);
    CloakPivot->SetRelativeLocation(FVector(-16.0, 0.0, 32.0));

    LeftArm = CreateDefaultSubobject<USceneComponent>(TEXT("LeftArm"));
    LeftArm->SetupAttachment(ChestPivot);
    LeftArm->SetRelativeLocation(FVector(2.0, -28.0, 24.0));

    LeftForearm = CreateDefaultSubobject<USceneComponent>(TEXT("LeftForearm"));
    LeftForearm->SetupAttachment(LeftArm);
    LeftForearm->SetRelativeLocation(FVector(0.0, 0.0, -24.0));

    RightArm = CreateDefaultSubobject<USceneComponent>(TEXT("RightArm"));
    RightArm->SetupAttachment(ChestPivot);
    RightArm->SetRelativeLocation(FVector(2.0, 28.0, 24.0));

    RightForearm = CreateDefaultSubobject<USceneComponent>(TEXT("RightForearm"));
    RightForearm->SetupAttachment(RightArm);
    RightForearm->SetRelativeLocation(FVector(0.0, 0.0, -24.0));

    LeftLeg = CreateDefaultSubobject<USceneComponent>(TEXT("LeftLeg"));
    LeftLeg->SetupAttachment(RiderBody);
    LeftLeg->SetRelativeLocation(FVector(0.0, -13.0, -22.0));

    LeftShin = CreateDefaultSubobject<USceneComponent>(TEXT("LeftShin"));
    LeftShin->SetupAttachment(LeftLeg);
    LeftShin->SetRelativeLocation(FVector(0.0, 0.0, -30.0));

    RightLeg = CreateDefaultSubobject<USceneComponent>(TEXT("RightLeg"));
    RightLeg->SetupAttachment(RiderBody);
    RightLeg->SetRelativeLocation(FVector(0.0, 13.0, -22.0));

    RightShin = CreateDefaultSubobject<USceneComponent>(TEXT("RightShin"));
    RightShin->SetupAttachment(RightLeg);
    RightShin->SetRelativeLocation(FVector(0.0, 0.0, -30.0));
}

void AReedPlayer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AReedPlayer, Slot);
    DOREPLIFETIME(AReedPlayer, MountedWyrm);
    DOREPLIFETIME(AReedPlayer, FlightSpeed);
    DOREPLIFETIME(AReedPlayer, FlightPitch);
    DOREPLIFETIME(AReedPlayer, Vigor);
    DOREPLIFETIME(AReedPlayer, bTailwind);
    DOREPLIFETIME(AReedPlayer, BankAngle);
    DOREPLIFETIME(AReedPlayer, WingbeatVisualTimer);
    DOREPLIFETIME(AReedPlayer, DashQuirkTimer);
    DOREPLIFETIME(AReedPlayer, bSprinting);
}

void AReedPlayer::AssignSlot(int32 InSlot)
{
    if (!HasAuthority() || (InSlot != 1 && InSlot != 2)) return;
    Slot = InSlot;
    OnRep_Slot();
    ForceNetUpdate();
}

void AReedPlayer::OnRep_Slot()
{
    const FLinearColor Color = Slot == 1 ? FLinearColor(.86f, .20f, .07f) : FLinearColor(.06f, .48f, .44f);
    if (Tunic)
    {
        Tunic->SetColorParameterValueOnMaterials(TEXT("Color"), Color);
    }
    if (CloakMesh)
    {
        CloakMesh->SetColorParameterValueOnMaterials(TEXT("Color"), Color * 0.78f);
    }
    if (ClientOverlay.IsValid() && (Slot == 1 || Slot == 2))
    {
        ClientOverlay->SetPlayerSlot(Slot);
        bHasFlightOverlayState = false;
    }
}

void AReedPlayer::OnRep_MountedWyrm()
{
    bHasLastAimYaw = false;
    bUseControllerRotationYaw = (MountedWyrm == nullptr);
    if (MountedWyrm)
    {
        MountBlendAlpha = 0.f;
        bSprinting = false;
    }
    if (UCharacterMovementComponent* Move = GetCharacterMovement())
    {
        Move->SetMovementMode(MountedWyrm ? MOVE_Flying : MOVE_Walking);
    }
    bHasFlightOverlayState = false;
}

void AReedPlayer::DismountWyrm()
{
    if (!HasAuthority() || !MountedWyrm) return;
    MountedWyrm->Dismount(this);
    MountedWyrm = nullptr;
    FlightSpeed = 0.f;
    FlightPitch = 0.f;
    bTailwind = false;
    BankAngle = 0.f;
    WingbeatVisualTimer = 0.f;
    DashQuirkTimer = 0.f;
    bHasLastAimYaw = false;
    bUseControllerRotationYaw = true;
    if (UCharacterMovementComponent* Move = GetCharacterMovement())
    {
        Move->SetMovementMode(MOVE_Walking);
        Move->Velocity = FVector::ZeroVector;
    }
    bHasFlightOverlayState = false;
    ForceNetUpdate();
}

void AReedPlayer::UpdateFlightOverlay(float DeltaSeconds)
{
    AReedGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AReedGameMode>() : nullptr;
    if (!ClientOverlay.IsValid() && !Mode)
    {
        return;
    }

    if (bTailwind)
    {
        bDiscoveredTailwind = true;
    }
    if (MountedWyrm && AReedClearing::WindAt(GetActorLocation()).bInThermal)
    {
        bDiscoveredThermal = true;
    }

    bool bSensedCurrent = false;
    if (UWorld* World = GetWorld())
    {
        for (TActorIterator<AReedCreature> It(World); It; ++It)
        {
            if (It->Slot == Slot)
            {
                bSensedCurrent = It->bHasCurrentSense;
                if (It->Reaction == TEXT("chase") || It->Reaction == TEXT("nudge") || It->Reaction == TEXT("inspect"))
                {
                    bDiscoveredPlay = true;
                }
                break;
            }
        }
        if (!bDiscoveredMatOnClay)
        {
            for (TActorIterator<AReedMat> It(World); It; ++It)
            {
                if (It->GetHolder()) continue;
                const FVector MatLoc = It->GetActorLocation();
                if (MatLoc.X >= 920.0 && MatLoc.X < 1380.0 && FMath::Abs(MatLoc.Y) <= 950.0)
                {
                    bDiscoveredMatOnClay = true;
                    break;
                }
            }
        }
    }

    AReedWyrm* CardWyrm = MountedWyrm.Get();
    if (!CardWyrm && GetWorld())
    {
        AReedWyrm* NearestWyrm = nullptr;
        double BestDist = 600.0;
        AReedWyrm* SlotWyrm = nullptr;
        for (TActorIterator<AReedWyrm> It(GetWorld()); It; ++It)
        {
            if (It->Slot == Slot)
            {
                SlotWyrm = *It;
            }
            const double Dist = FVector::Dist2D(GetActorLocation(), It->GetActorLocation());
            if (Dist <= BestDist)
            {
                BestDist = Dist;
                NearestWyrm = *It;
            }
        }
        CardWyrm = NearestWyrm ? NearestWyrm : SlotWyrm;
    }

    const bool bMounted = (MountedWyrm != nullptr);
    const bool bDashActive = (DashQuirkTimer > 0.f);
    const int32 VigorCharges = FMath::Clamp(FMath::FloorToInt(Vigor + 0.001f), 0, 3);
    const int32 SpeedBucket = FMath::RoundToInt(FlightSpeed / 10.f);
    const FString WyrmName = CardWyrm ? CardWyrm->GetProfile().Name : FString();
    const bool bHasWyrm = (CardWyrm != nullptr);

    if (!CampBasket.IsValid())
    {
        TActorIterator<AReedBasket> It(GetWorld());
        if (It) CampBasket = *It;
    }
    int32 BasketSteps = 0;
    EReedSaveStatus SaveStatus = EReedSaveStatus::Connecting;
    if (CampBasket.IsValid())
    {
        BasketSteps = static_cast<int32>(CampBasket->GetStage());
        if (CampBasket->IsOffline()) SaveStatus = EReedSaveStatus::Offline;
        else if (CampBasket->IsConnected())
            SaveStatus = CampBasket->IsSaving() ? EReedSaveStatus::Saving : EReedSaveStatus::Ready;
    }

    HudUpdateCooldown = FMath::Max(0.f, HudUpdateCooldown - DeltaSeconds);
    const bool bDiscreteChanged = !bHasFlightOverlayState ||
        BasketSteps != LastBasketSteps || SaveStatus != LastSaveStatus ||
        bMounted != bLastOverlayMounted ||
        VigorCharges != LastOverlayVigor ||
        bTailwind != bLastOverlayTailwind ||
        bDashActive != bLastOverlayDashActive ||
        bHasWyrm != bLastOverlayHasWyrm ||
        WyrmName != LastOverlayWyrmName ||
        bDiscoveredPlay != bLastOverlayPlay ||
        bDiscoveredMatOnClay != bLastOverlayMat ||
        bSensedCurrent != bLastOverlaySense ||
        bDiscoveredTailwind != bLastOverlayTailDisc ||
        bDiscoveredThermal != bLastOverlayThermal;
    const bool bSpeedChanged = (SpeedBucket != LastOverlaySpeed) && (HudUpdateCooldown <= 0.f);
    if (!bDiscreteChanged && !bSpeedChanged)
    {
        return;
    }

    HudUpdateCooldown = 0.05f;
    bHasFlightOverlayState = true;
    LastBasketSteps = BasketSteps;
    LastSaveStatus = SaveStatus;
    bLastOverlayMounted = bMounted;
    LastOverlayVigor = VigorCharges;
    bLastOverlayTailwind = bTailwind;
    bLastOverlayDashActive = bDashActive;
    bLastOverlayHasWyrm = bHasWyrm;
    LastOverlayWyrmName = WyrmName;
    LastOverlaySpeed = SpeedBucket;
    bLastOverlayPlay = bDiscoveredPlay;
    bLastOverlayMat = bDiscoveredMatOnClay;
    bLastOverlaySense = bSensedCurrent;
    bLastOverlayTailDisc = bDiscoveredTailwind;
    bLastOverlayThermal = bDiscoveredThermal;

    FReedHudState State;
    State.PlayerSlot = (Slot == 2) ? 2 : 1;
    State.bUseSplitScreenKeys = IsSplitScreenGuest();
    State.bMounted = bMounted;
    State.FlightSpeed = FlightSpeed;
    State.Vigor = Vigor;
    State.bTailwind = bTailwind;
    State.bDashQuirkActive = bDashActive;
    if (CardWyrm)
    {
        const FReedWyrmProfile Profile = CardWyrm->GetProfile();
        State.bHasWyrmInfo = true;
        State.WyrmName = Profile.Name;
        State.TraitName = Profile.TraitName;
        State.TraitDesc = Profile.TraitDesc;
        State.QuirkName = Profile.QuirkName;
        State.QuirkDesc = Profile.QuirkDesc;
        State.SpeedStat = Profile.SpeedStat;
        State.LiftStat = Profile.LiftStat;
        State.AgilityStat = Profile.AgilityStat;
        State.VigorStat = Profile.VigorStat;
    }
    State.BasketSteps = BasketSteps;
    State.SaveStatus = SaveStatus;
    State.bCompanionPlayed = bDiscoveredPlay;
    State.bPlacedMatOnClay = bDiscoveredMatOnClay;
    State.bSensedCurrent = bSensedCurrent;
    State.bCaughtTailwind = bDiscoveredTailwind;
    State.bRodeThermal = bDiscoveredThermal;

    if (ClientOverlay.IsValid())
    {
        ClientOverlay->UpdateHud(State);
    }
    if (Mode && (Slot == 1 || Slot == 2))
    {
        Mode->UpdateHud(Slot, State);
    }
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

void AReedPlayer::OnRep_Controller()
{
    Super::OnRep_Controller();
    EnsureClientOverlay();
}

void AReedPlayer::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (ClientOverlay.IsValid())
    {
        if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
        {
            Viewport->RemoveViewportWidgetForPlayer(nullptr, ClientOverlay.ToSharedRef());
        }
        ClientOverlay.Reset();
    }
    Super::EndPlay(EndPlayReason);
}

void AReedPlayer::EnsureClientOverlay()
{
    if (ClientOverlay.IsValid() || GetNetMode() != NM_Client || !IsLocallyControlled() ||
        !FSlateApplication::IsInitialized() || !FApp::CanEverRender())
    {
        return;
    }
    APlayerController* PC = GetController<APlayerController>();
    ULocalPlayer* LP = PC ? PC->GetLocalPlayer() : nullptr;
    UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
    if (LP && Viewport)
    {
        Viewport->SetMouseCaptureMode(EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown);
        Viewport->SetMouseLockMode(EMouseLockMode::LockOnCapture);
        Viewport->SetHideCursorDuringCapture(true);
        if (PC)
        {
            PC->SetShowMouseCursor(false);
            PC->SetInputMode(FInputModeGameOnly());
        }
        ClientOverlay = SNew(SReedControlsOverlay).PlayerSlot(Slot == 2 ? 2 : 1);
        ClientOverlay->SetChromeVisible(bClientOverlayVisible);
        ClientOverlay->SetCharacterPaneVisible(bClientCharacterPaneVisible);
        FReedMenuCallbacks Callbacks;
        Callbacks.OnResume = [this]() { SetClientGameMenuVisible(false); };
        Callbacks.OnOpenCharacterPane = [this]()
        {
            SetClientGameMenuVisible(false);
            bClientCharacterPaneVisible = true;
            if (ClientOverlay.IsValid()) ClientOverlay->SetCharacterPaneVisible(true);
        };
        Callbacks.OnToggleHudChrome = [this]()
        {
            ToggleControlsOverlay();
            RefreshClientMenuOptions();
        };
        Callbacks.OnMouseSensitivityChanged = [this](float Value) { SetMouseSensitivity(Value); };
        Callbacks.OnInvertLookYChanged = [this](bool bInvert) { SetInvertLookY(bInvert); };
        Callbacks.OnToggleWindowMode = [this]()
        {
            if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
            {
                const bool bIsFull = Settings->GetFullscreenMode() != EWindowMode::Windowed;
                Settings->SetFullscreenMode(bIsFull ? EWindowMode::Windowed : EWindowMode::WindowedFullscreen);
                Settings->ApplyResolutionSettings(false);
                Settings->SaveSettings();
            }
            RefreshClientMenuOptions();
        };
        Callbacks.OnReturnToClearing = [this]()
        {
            SetClientGameMenuVisible(false);
            ReturnToClearing();
        };
        Callbacks.OnExitGame = [this]()
        {
            UKismetSystemLibrary::QuitGame(GetWorld(), GetController<APlayerController>(), EQuitPreference::Quit, false);
        };
        ClientOverlay->SetMenuCallbacks(Callbacks);
        RefreshClientMenuOptions();
        Viewport->AddViewportWidgetForPlayer(LP, ClientOverlay.ToSharedRef(), 10);
        bHasFlightOverlayState = false;
    }
}

void AReedPlayer::ToggleControlsOverlay()
{
    if (GetNetMode() != NM_Client || !IsLocallyControlled()) return;
    bClientOverlayVisible = !bClientOverlayVisible;
    if (ClientOverlay.IsValid())
    {
        ClientOverlay->SetChromeVisible(bClientOverlayVisible);
    }
}

void AReedPlayer::ToggleCharacterPane()
{
    if (GetNetMode() != NM_Client || !IsLocallyControlled()) return;
    bClientCharacterPaneVisible = !bClientCharacterPaneVisible;
    if (ClientOverlay.IsValid())
    {
        ClientOverlay->SetCharacterPaneVisible(bClientCharacterPaneVisible);
    }
}

void AReedPlayer::RefreshClientMenuOptions()
{
    if (!ClientOverlay.IsValid()) return;
    FReedMenuOptions Opts;
    Opts.MouseSensitivity = MouseSensitivity;
    Opts.bInvertLookY = bInvertLookY;
    Opts.bShowHudChrome = bClientOverlayVisible;
    if (const UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
    {
        Opts.bFullscreen = Settings->GetFullscreenMode() != EWindowMode::Windowed;
    }
    ClientOverlay->SetMenuOptions(Opts);
}

void AReedPlayer::SetClientGameMenuVisible(bool bVisible)
{
    if (GetNetMode() != NM_Client || !IsLocallyControlled()) return;
    bGameMenuOpen = bVisible;
    if (ClientOverlay.IsValid())
    {
        if (bVisible) RefreshClientMenuOptions();
        ClientOverlay->SetGameMenuVisible(bVisible);
    }
    UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
    APlayerController* PC = GetController<APlayerController>();
    if (bVisible)
    {
        if (FSlateApplication::IsInitialized())
        {
            FSlateApplication& Slate = FSlateApplication::Get();
            Slate.ReleaseAllPointerCapture();
            if (Viewport)
            {
                if (TSharedPtr<SWindow> Win = Viewport->GetWindow(); Win.IsValid())
                {
                    if (TSharedPtr<GenericApplication> App = Slate.GetPlatformApplication(); App.IsValid())
                    {
                        App->SetHighPrecisionMouseMode(false, Win->GetNativeWindow());
                    }
                }
            }
        }
        if (PC)
        {
            PC->FlushPressedKeys();
            PC->SetShowMouseCursor(true);
            FInputModeGameAndUI Mode;
            Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            Mode.SetHideCursorDuringCapture(false);
            PC->SetInputMode(Mode);
        }
    }
    else
    {
        if (Viewport)
        {
            Viewport->SetMouseCaptureMode(EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown);
            Viewport->SetMouseLockMode(EMouseLockMode::LockOnCapture);
            Viewport->SetHideCursorDuringCapture(true);
        }
        if (PC)
        {
            PC->SetShowMouseCursor(false);
            PC->SetInputMode(FInputModeGameOnly());
        }
    }
}

void AReedPlayer::HandleEscape()
{
    if (GetNetMode() != NM_Client || !IsLocallyControlled()) return;
    if (bClientCharacterPaneVisible)
    {
        bClientCharacterPaneVisible = false;
        if (ClientOverlay.IsValid()) ClientOverlay->SetCharacterPaneVisible(false);
        return;
    }
    SetClientGameMenuVisible(!bGameMenuOpen);
}

void AReedPlayer::UnPossessed()
{
    // The controller may already have released its pawn by GameMode::Logout.
    if (HasAuthority())
    {
        if (MountedWyrm)
        {
            DismountWyrm();
        }
        TArray<AActor*> Attached;
        GetAttachedActors(Attached);
        for (AActor* Actor : Attached)
        {
            if (AReedBall* Ball = Cast<AReedBall>(Actor)) Ball->DropIfHeldBy(this);
            if (AReedMat* Mat = Cast<AReedMat>(Actor)) Mat->DropIfHeldBy(this);
        }
    }
    Super::UnPossessed();
}

void AReedPlayer::BeginPlay()
{
    Super::BeginPlay();
#if WITH_EDITOR
    if (GetNetMode() != NM_DedicatedServer && FParse::Value(FCommandLine::Get(), TEXT("ReedTest="), Scenario))
    {
        FTimerHandle Timer;
        GetWorldTimerManager().SetTimer(Timer, this, &AReedPlayer::SmokeStep, .1f, true);
    }
#endif
    if (GetNetMode() == NM_DedicatedServer) return;
    EnsureClientOverlay();
    auto PartOn = [this](USceneComponent* Parent, FVector At, FVector Size, FLinearColor Tint,
        EReedMaterialPreset Preset = EReedMaterialPreset::WovenCloth, const TCHAR* Mesh = TEXT("Sphere"),
        FRotator Rot = FRotator::ZeroRotator, float Roughness = -1.f)
    {
        return ReedShapes::TexturedPart(this, Parent, Mesh, At, Size / 100., Tint, Preset, 2.f, Rot, true, Roughness);
    };
    const FLinearColor Leather(.36f, .21f, .12f);
    const FLinearColor DarkBoot(.20f, .13f, .08f);
    const FLinearColor Iron(.42f, .46f, .52f);
    const FLinearColor FurTrim(.72f, .64f, .52f);
    const FLinearColor Gold(.92f, .72f, .30f);
    const FLinearColor Skin(.92f, .74f, .60f);
    const FLinearColor Flax(.96f, .88f, .72f);
    const FLinearColor HairColor = (Slot == 2) ? FLinearColor(.16f, .12f, .10f) : FLinearColor(.62f, .30f, .14f);

    // A flared ox horn with a gilded lip. Parent it at the mouth so it follows head motion.
    ReedShapes::TaperedLoft(this, Horn, FVector::ZeroVector, FRotator::ZeroRotator,
        {{0,0,0}, {8,0,-1}, {18,0,-2}, {29,0,0}, {40,0,6}, {51,0,15}},
        {{1.8,1.8}, {2.5,2.5}, {3,3}, {4.7,4.7}, {7,7}, {10,10}},
        Flax, EReedMaterialPreset::SmoothSkin);
    PartOn(Horn, {51,0,15}, {22,22,3}, Gold, EReedMaterialPreset::ArmorMetal, TEXT("Cylinder"), FRotator(-51,0,0));
    PartOn(Horn, {52.2,0,16}, {18,18,1}, DarkBoot, EReedMaterialPreset::TreeBark, TEXT("Cylinder"), FRotator(-51,0,0));
    PartOn(Horn, {29,0,0}, {11,11,4}, Gold, EReedMaterialPreset::ArmorMetal, TEXT("Cylinder"), FRotator(-70,0,0));
    Horn->SetVisibility(false, true);

    // Heroic WoW-Norse V-taper torso + flared knee-length war-tunic skirt with baked dark-hem gradient!
    {
        TArray<FVector> TorsoC = { {0,0,-38}, {0,0,-22}, {0,0,-8}, {0,0,8}, {0,0,26}, {0,0,36} };
        TArray<FVector2D> TorsoR = { {21,15}, {17,13}, {14,11}, {18,13}, {22,14}, {13,10} };
        TArray<FLinearColor> TorsoCols = {
            FLinearColor(0.55f, 0.50f, 0.46f),
            FLinearColor(0.76f, 0.72f, 0.68f),
            FLinearColor(0.88f, 0.86f, 0.84f),
            FLinearColor(0.96f, 0.94f, 0.92f),
            FLinearColor(1.00f, 0.98f, 0.95f),
            FLinearColor(0.92f, 0.88f, 0.84f)
        };
        Tunic = ReedShapes::TaperedLoft(this, ChestPivot, FVector::ZeroVector, FRotator::ZeroRotator,
            TorsoC, TorsoR, Flax, EReedMaterialPreset::NorseTunic, 1.5f, &TorsoCols, 12);
    }

    // Braided leather war-belt, golden Norse rune buckle, & shaggy wolf-fur shoulder mantle.
    PartOn(ChestPivot, {0, 0, -8}, {32, 30, 9}, Leather, EReedMaterialPreset::TreeBark);
    PartOn(ChestPivot, {13, 0, -8}, {6, 14, 11}, Gold, EReedMaterialPreset::ArmorMetal, TEXT("Cube"));
    PartOn(ChestPivot, {-2, 0, 29}, {40, 56, 16}, FurTrim, EReedMaterialPreset::PipFur);
    PartOn(ChestPivot, {-2, 0, 34}, {26, 36, 10}, Leather, EReedMaterialPreset::TreeBark);

    // Fixed physically thick double-sided Nordic cloak with warm gold-hem baked gradient!
    CloakMesh = ReedShapes::DrapedCloak(this, CloakPivot, FVector::ZeroVector, FRotator::ZeroRotator,
        40.f, 66.f, 82.f, 16.f, Flax, EReedMaterialPreset::NorseTunic,
        FLinearColor(1.0f, 0.98f, 0.94f), FLinearColor(0.68f, 0.62f, 0.56f));
    OnRep_Slot();

    // Strapped Norse wooden buckler shield mounted flat on the cloak back (Cylinder flat face along local Z -> pitch 90 to X).
    PartOn(CloakPivot, {-12, 4, -22}, {46, 46, 5}, Leather, EReedMaterialPreset::TreeBark, TEXT("Cylinder"), FRotator(90.f, 0.f, 0.f));
    PartOn(CloakPivot, {-15, 4, -22}, {8, 14, 14}, Iron, EReedMaterialPreset::ArmorMetal, TEXT("Sphere"));
    PartOn(CloakPivot, {-11.5, 4, -22}, {50, 50, 3.5}, Gold, EReedMaterialPreset::ArmorMetal, TEXT("Cylinder"), FRotator(90.f, 0.f, 0.f));

    // Solid neck bridging shoulders to jaw + realistic heroic-scale Norse head (SmoothSkin, zero fabric weave!).
    {
        TArray<FVector> NeckC = { {0,0,-8}, {0,0,0}, {0,0,8} };
        TArray<FVector2D> NeckR = { {8.0,8.0}, {7.5,7.5}, {7.5,7.5} };
        ReedShapes::TaperedLoft(this, HeadPivot, FVector::ZeroVector, FRotator::ZeroRotator,
            NeckC, NeckR, Skin, EReedMaterialPreset::SmoothSkin, 1.f, nullptr, 10);

        TArray<FVector> HeadC = { {0,0,0}, {2,0,8}, {1,0,18}, {-1,0,26} };
        TArray<FVector2D> HeadR = { {9,10}, {12,13}, {12.5,13}, {8.5,8.5} };
        ReedShapes::TaperedLoft(this, HeadPivot, FVector::ZeroVector, FRotator::ZeroRotator,
            HeadC, HeadR, Skin, EReedMaterialPreset::SmoothSkin, 1.f, nullptr, 10);
    }
    // Nose bridge & brow ridge.
    PartOn(HeadPivot, {12, 0, 12}, {5, 4, 7}, Skin, EReedMaterialPreset::SmoothSkin, TEXT("Cube"));
    // Braided Norse beard / hair lock framing the jaw.
    PartOn(HeadPivot, {6, 0, 3}, {10, 15, 11}, HairColor, EReedMaterialPreset::TreeBark);
    // Fur-lined Nordic ranger hood & iron Viking brow circlet (NO UFO saucer hat!).
    {
        TArray<FVector> HoodC = { {-4,0,10}, {-6,0,20}, {-10,0,27}, {-18,0,23} };
        TArray<FVector2D> HoodR = { {15.5,14.5}, {15,15}, {11,11}, {5,5} };
        ReedShapes::TaperedLoft(this, HeadPivot, FVector::ZeroVector, FRotator::ZeroRotator,
            HoodC, HoodR, Leather, EReedMaterialPreset::NorseTunic, 1.5f, nullptr, 10);
    }
    PartOn(HeadPivot, {2, 0, 21}, {26, 26, 5}, Iron, EReedMaterialPreset::ArmorMetal, TEXT("Cylinder"));
    PartOn(HeadPivot, {13, 0, 21}, {5, 6, 7}, Gold, EReedMaterialPreset::ArmorMetal, TEXT("Cube"));

    for (double Side : {-1., 1.})
    {
        // Expressive eyes.
        ReedShapes::Part(this, HeadPivot, TEXT("Sphere"), {12.5, Side * 5.2, 13.5}, {0.038, 0.038, 0.045}, FLinearColor(.08f, .06f, .05f));
        // Broad heroic hammered-iron & fur WoW shoulder pauldrons with gilded rim!
        PartOn(ChestPivot, {0, Side * 27, 26}, {28, 22, 18}, Iron, EReedMaterialPreset::ArmorMetal, TEXT("Sphere"), FRotator(0.f, 0.f, static_cast<float>(Side * 22.f)));
        PartOn(ChestPivot, {0, Side * 29, 20}, {30, 24, 6}, Gold, EReedMaterialPreset::ArmorMetal, TEXT("Cube"), FRotator(0.f, 0.f, static_cast<float>(Side * 22.f)));
        // Sculpted small Norse wing/horn crest on helm brow.
        ReedShapes::CurvedHorn(this, HeadPivot, FVector(0.f, Side * 13.f, 22.f), FRotator(16.f, static_cast<float>(Side * 20.f), 0.f),
            16.f, 2.4f, 9.f, static_cast<float>(Side * 7.f), Gold, EReedMaterialPreset::ArmorMetal);

        // Heroic 2-segment arms (muscular sleeve, iron-rimmed bracer & SmoothSkin hand).
        USceneComponent* ArmPivot = Side < 0 ? LeftArm.Get() : RightArm.Get();
        USceneComponent* ForearmPivot = Side < 0 ? LeftForearm.Get() : RightForearm.Get();
        USceneComponent* LegPivot = Side < 0 ? LeftLeg.Get() : RightLeg.Get();
        USceneComponent* ShinPivot = Side < 0 ? LeftShin.Get() : RightShin.Get();

        TArray<FVector> UpperArmC = { {0,0,0}, {1,0,-12}, {2,0,-24} };
        TArray<FVector2D> UpperArmR = { {9,8.5}, {8,7.5}, {7,6.5} };
        ReedShapes::TaperedLoft(this, ArmPivot, FVector::ZeroVector, FRotator::ZeroRotator, UpperArmC, UpperArmR, Flax, EReedMaterialPreset::NorseTunic, 1.f, nullptr, 8);
        PartOn(ForearmPivot, {2, 0, -11}, {15, 14, 24}, Leather, EReedMaterialPreset::TreeBark);
        PartOn(ForearmPivot, {2, 0, -16}, {16, 15, 6}, Iron, EReedMaterialPreset::ArmorMetal, TEXT("Cylinder"));
        PartOn(ForearmPivot, {3, 0, -24}, {13, 12, 11}, Skin, EReedMaterialPreset::SmoothSkin);

        // Heroic 2-segment legs (thigh, iron knee-guard, fur-cuffed Viking boot).
        TArray<FVector> ThighC = { {0,0,0}, {0,0,-14}, {1,0,-28} };
        TArray<FVector2D> ThighR = { {10.5,10}, {9.5,9}, {8,7.5} };
        ReedShapes::TaperedLoft(this, LegPivot, FVector::ZeroVector, FRotator::ZeroRotator, ThighC, ThighR, Leather, EReedMaterialPreset::WovenCloth, 1.f, nullptr, 8);
        PartOn(ShinPivot, {7, 0, -2}, {9, 13, 11}, Iron, EReedMaterialPreset::ArmorMetal, TEXT("Cube"));
        PartOn(ShinPivot, {0, 0, -6}, {20, 20, 10}, FurTrim, EReedMaterialPreset::PipFur);
        PartOn(ShinPivot, {1, 0, -20}, {17, 17, 28}, DarkBoot, EReedMaterialPreset::TreeBark);
        PartOn(ShinPivot, {7, 0, -33}, {32, 19, 13}, DarkBoot, EReedMaterialPreset::TreeBark);
    }
}

bool AReedPlayer::IsSplitScreenGuest() const
{
    if (!FParse::Param(FCommandLine::Get(), TEXT("KinweaveSplitScreen")))
    {
        return false;
    }
    const APlayerController* PC = GetController<APlayerController>();
    const ULocalPlayer* LP = PC ? PC->GetLocalPlayer() : nullptr;
    const UGameInstance* GI = GetGameInstance();
    return LP && GI && GI->GetNumLocalPlayers() > 1 && GI->GetLocalPlayerByIndex(1) == LP;
}

void AReedPlayer::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindKey(EKeys::Gamepad_FaceButton_Bottom, IE_Pressed, this, &AReedPlayer::Interact);
    Input->BindKey(EKeys::Gamepad_DPad_Down, IE_Pressed, this, &AReedPlayer::Dismount);
    Input->BindKey(EKeys::Gamepad_DPad_Up, IE_Pressed, this, &AReedPlayer::CallWyrm);
    Input->BindKey(EKeys::Gamepad_RightShoulder, IE_Pressed, this, &AReedPlayer::ThrowOrGustSurge);
    Input->BindKey(EKeys::Gamepad_RightTrigger, IE_Pressed, this, &AReedPlayer::ThrowOrGustSurge);
    Input->BindKey(EKeys::Gamepad_FaceButton_Right, IE_Pressed, this, &AReedPlayer::KickOrGustSurge);
    Input->BindKey(EKeys::Gamepad_LeftShoulder, IE_Pressed, this, &AReedPlayer::KickOrGustSurge);
    Input->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Pressed, this, &AReedPlayer::JumpOrWingbeatPressed);
    Input->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Released, this, &AReedPlayer::JumpOrWingbeatReleased);
    Input->BindKey(EKeys::Gamepad_LeftThumbstick, IE_Pressed, this, &AReedPlayer::ToggleGamepadSprint);
    if (IsSplitScreenGuest())
    {
        Input->BindKey(EKeys::U, IE_Pressed, this, &AReedPlayer::Interact);
        Input->BindKey(EKeys::M, IE_Pressed, this, &AReedPlayer::Dismount);
        Input->BindKey(EKeys::N, IE_Pressed, this, &AReedPlayer::CallWyrm);
        Input->BindKey(EKeys::O, IE_Pressed, this, &AReedPlayer::ThrowOrGustSurge);
        Input->BindKey(EKeys::P, IE_Pressed, this, &AReedPlayer::KickOrGustSurge);
        Input->BindKey(EKeys::RightShift, IE_Pressed, this, &AReedPlayer::JumpOrWingbeatPressed);
        Input->BindKey(EKeys::RightShift, IE_Released, this, &AReedPlayer::JumpOrWingbeatReleased);
        Input->BindKey(EKeys::RightControl, IE_Pressed, this, &AReedPlayer::OnSprintOrSurgePressed);
        Input->BindKey(EKeys::RightControl, IE_Released, this, &AReedPlayer::OnSprintReleased);
    }
    else
    {
        Input->BindKey(EKeys::E, IE_Pressed, this, &AReedPlayer::Interact);
        Input->BindKey(EKeys::X, IE_Pressed, this, &AReedPlayer::Dismount);
        Input->BindKey(EKeys::H, IE_Pressed, this, &AReedPlayer::CallWyrm);
        Input->BindKey(EKeys::LeftShift, IE_Pressed, this, &AReedPlayer::OnSprintOrSurgePressed);
        Input->BindKey(EKeys::LeftShift, IE_Released, this, &AReedPlayer::OnSprintReleased);
        Input->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AReedPlayer::JumpOrWingbeatPressed);
        Input->BindKey(EKeys::SpaceBar, IE_Released, this, &AReedPlayer::JumpOrWingbeatReleased);
        Input->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AReedPlayer::ThrowOrGustSurge);
        Input->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AReedPlayer::KickOrGustSurge);
        Input->BindAxisKey(EKeys::MouseX, this, &AReedPlayer::TurnRight);
        Input->BindAxisKey(EKeys::MouseY, this, &AReedPlayer::LookUp);
        if (GetNetMode() == NM_Client)
        {
            Input->BindKey(EKeys::F1, IE_Pressed, this, &AReedPlayer::ToggleControlsOverlay);
            Input->BindKey(EKeys::Tab, IE_Pressed, this, &AReedPlayer::ToggleCharacterPane);
            Input->BindKey(EKeys::Escape, IE_Pressed, this, &AReedPlayer::HandleEscape);
        }
    }
}

void AReedPlayer::TurnRight(float Value)
{
    if (bGameMenuOpen) return;
    AddControllerYawInput(Value * MouseSensitivity);
}

void AReedPlayer::LookUp(float Value)
{
    if (bGameMenuOpen) return;
    const float Sign = (GetDefault<UInputSettings>()->bEnableLegacyInputScales ? -1.f : 1.f) * (bInvertLookY ? -1.f : 1.f);
    AddControllerPitchInput(Value * MouseSensitivity * Sign);
}

void AReedPlayer::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (CameraArm)
    {
        const float TargetArmLen = MountedWyrm ? 640.f : 395.f;
        CameraArm->TargetArmLength = FMath::FInterpTo(CameraArm->TargetArmLength, TargetArmLen, DeltaSeconds, 5.f);
    }
    if (ViewCamera)
    {
        float TargetFov = 90.f;
        if (MountedWyrm)
        {
            TargetFov = (bTailwind || DashQuirkTimer > 0.f) ? 104.f : 94.f;
        }
        else if (bSprinting && GetVelocity().Size2D() > 300.f)
        {
            TargetFov = 96.f;
        }
        ViewCamera->SetFieldOfView(FMath::FInterpTo(ViewCamera->FieldOfView, TargetFov, DeltaSeconds, 5.f));
    }
    LandingDipTimer = FMath::Max(0.f, LandingDipTimer - DeltaSeconds);

    bool bNearGroundWhileMounted = false;
    float TurnAgilityScale = 1.0f;
    if (MountedWyrm && (HasAuthority() || IsLocallyControlled()))
    {
        const FReedWyrmProfile Profile = MountedWyrm->GetProfile();
        const float MaxSpeed = 2200.f + (Profile.SpeedStat - 7) * 120.f;         // Sora 2440, Brine 2200
        const float ThermalLiftScale = 1.0f + (Profile.LiftStat - 7) * 0.12f;    // Sora 1.00, Brine 1.24
        TurnAgilityScale = 1.0f + (Profile.AgilityStat - 7) * 0.10f;             // Sora 1.10, Brine 1.00
        const float VigorRegenScale = 1.0f + (Profile.VigorStat - 7) * 0.12f;    // Sora 1.12, Brine 1.24

        UCharacterMovementComponent* Move = GetCharacterMovement();
        if (IsLocallyControlled())
        {
            if (APlayerController* LocalPC = GetController<APlayerController>())
            {
                FRotator ClampedRot = LocalPC->GetControlRotation();
                ClampedRot.Pitch = FMath::Clamp(FRotator::NormalizeAxis(ClampedRot.Pitch), -65.f, 55.f);
                LocalPC->SetControlRotation(ClampedRot);
            }
        }

        const FRotator AimRot = Controller ? Controller->GetControlRotation() : GetActorRotation();
        float YawDeltaRate = 0.f;
        if (bHasLastAimYaw && DeltaSeconds > KINDA_SMALL_NUMBER)
        {
            YawDeltaRate = FRotator::NormalizeAxis(AimRot.Yaw - LastAimYaw) / DeltaSeconds;
        }
        LastAimYaw = AimRot.Yaw;
        bHasLastAimYaw = true;

        if (UWorld* World = GetWorld())
        {
            FHitResult Hit;
            FCollisionQueryParams Params(SCENE_QUERY_STAT(WyrmGroundCheck), false, this);
            Params.AddIgnoredActor(MountedWyrm);
            const FVector Origin = GetActorLocation();
            bNearGroundWhileMounted = World->LineTraceSingleByChannel(
                Hit, Origin, Origin - FVector(0.0, 0.0, 130.0), ECC_Visibility, Params);
        }

        const float TurnRate = 200.f * TurnAgilityScale;
        if (FlightSpeed < 200.f && bNearGroundWhileMounted)
        {
            if (Move)
            {
                Move->MaxFlySpeed = 480.f;
                Move->MaxAcceleration = 1500.f;
                Move->BrakingDecelerationFlying = 1024.f;
            }
            Vigor = FMath::Clamp(Vigor + 0.45f * VigorRegenScale * DeltaSeconds, 0.f, 3.f);
            bTailwind = false;
            FlightPitch = FMath::FInterpTo(FlightPitch, 0.f, DeltaSeconds, 6.f);
            BankAngle = FMath::FInterpTo(BankAngle, 0.f, DeltaSeconds, 6.f);
            const float NewYaw = FMath::FixedTurn(GetActorRotation().Yaw, AimRot.Yaw, TurnRate * DeltaSeconds);
            SetActorRotation(FRotator(0.f, NewYaw, 0.f));
        }
        else
        {
            const float NormPitch = FRotator::NormalizeAxis(AimRot.Pitch);
            const float PitchRad = FMath::DegreesToRadians(NormPitch);
            FlightPitch = FMath::FInterpTo(FlightPitch, FMath::Clamp(NormPitch, -55.f, 45.f), DeltaSeconds, 6.f);
            FlightSpeed += (-FMath::Sin(PitchRad) * (PitchRad < 0.f ? 1450.f : 1100.f)) * DeltaSeconds;
            // Without active dive/surge/wingbeat input, airspeed bleeds down and gravity guides a landing.
            FlightSpeed = FMath::FInterpTo(FlightSpeed, 360.f, DeltaSeconds, 0.22f);
            FlightSpeed = FMath::Clamp(FlightSpeed, 360.f, MaxSpeed);

            const FReedWind Wind = AReedClearing::WindAt(GetActorLocation());
            const FVector ScaledLift = Wind.LiftVelocity * ThermalLiftScale;
            bool bDrafting = false;
            const FVector MyLoc = GetActorLocation();
            const FVector MyFwd = AimRot.Vector().GetSafeNormal();
            const float DraftCos = FMath::Cos(FMath::DegreesToRadians(35.f));
            if (UWorld* World = GetWorld())
            {
                for (TActorIterator<AReedPlayer> It(World); It; ++It)
                {
                    if (*It == this || !It->MountedWyrm) continue;
                    const FVector Delta = It->GetActorLocation() - MyLoc;
                    const double Dist = Delta.Size();
                    if (Dist >= 150.0 && Dist <= 900.0 &&
                        FVector::DotProduct(Delta / Dist, MyFwd) >= DraftCos)
                    {
                        bDrafting = true;
                        break;
                    }
                }
            }

            const float SpeedRatio = FMath::Clamp((FlightSpeed - 360.f) / 990.f, 0.f, 1.f);
            const float GlideSink = (Wind.bInThermal || Wind.bInRidgeLift) ? 0.f : FMath::Lerp(-360.f, -95.f, SpeedRatio);
            const FVector DesiredVel = MyFwd * FlightSpeed + ScaledLift +
                (bDrafting ? MyFwd * 120.f : FVector::ZeroVector) +
                FVector(0.0, 0.0, GlideSink);

            if (Move)
            {
                Move->MaxFlySpeed = FMath::Max(2600.f, MaxSpeed + 200.f);
                Move->MaxAcceleration = 4096.f;
                Move->BrakingDecelerationFlying = 250.f;
                FVector Vel = Move->Velocity;
                Vel.X = FMath::FInterpTo(Vel.X, DesiredVel.X, DeltaSeconds, 6.0f);
                Vel.Y = FMath::FInterpTo(Vel.Y, DesiredVel.Y, DeltaSeconds, 6.0f);
                // Let upward Wingbeat impulses crest naturally instead of snapping to level pitch.
                const float ZInterp = (Vel.Z > DesiredVel.Z && PitchRad > -0.175f) ? 1.2f : 6.0f;
                Vel.Z = FMath::FInterpTo(Vel.Z, DesiredVel.Z, DeltaSeconds, ZInterp);
                Move->Velocity = Vel;
            }

            const float NewYaw = FMath::FixedTurn(GetActorRotation().Yaw, AimRot.Yaw, TurnRate * DeltaSeconds);
            SetActorRotation(FRotator(0.f, NewYaw, 0.f));

            bTailwind = FlightSpeed >= 1350.f;
            const float Regen = (bTailwind ? 0.35f : 0.08f) +
                ((Wind.bInThermal || Wind.bInRidgeLift) ? 0.55f : 0.f) +
                (bDrafting ? 0.35f : 0.f);
            Vigor = FMath::Clamp(Vigor + Regen * VigorRegenScale * DeltaSeconds, 0.f, 3.f);
            BankAngle = FMath::FInterpTo(BankAngle, FMath::Clamp(YawDeltaRate * -0.45f, -38.f, 38.f), DeltaSeconds, 8.f);

            const bool bDescending = !Move || Move->Velocity.Z <= 30.f || DesiredVel.Z <= 0.f;
            if (bNearGroundWhileMounted && WingbeatVisualTimer <= 0.f && bDescending)
            {
                FlightSpeed = 0.f;
                FlightPitch = 0.f;
                bTailwind = false;
                BankAngle = 0.f;
                if (Move) Move->Velocity = FVector::ZeroVector;
            }
        }

        WingbeatVisualTimer = FMath::Max(0.f, WingbeatVisualTimer - DeltaSeconds);
        DashQuirkTimer = FMath::Max(0.f, DashQuirkTimer - DeltaSeconds);
    }
    else if (MountedWyrm)
    {
        // Keep quirk timer ticking smoothly on simulated proxies so partners see the full flip/roll.
        DashQuirkTimer = FMath::Max(0.f, DashQuirkTimer - DeltaSeconds);
    }
    else if (HasAuthority() || IsLocallyControlled())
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

    UpdateRiderPosture(DeltaSeconds);
    UpdateFlightOverlay(DeltaSeconds);

    APlayerController* PC = GetController<APlayerController>();
    if (!PC || !PC->IsLocalController() || bGameMenuOpen) return;

    auto ApplyDeadzone = [](float Value)
    {
        constexpr float Deadzone = 0.15f;
        return FMath::Abs(Value) < Deadzone ? 0.f : Value;
    };

    const bool bGuest = IsSplitScreenGuest();
    float Forward = bGuest
        ? (PC->IsInputKeyDown(EKeys::I) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::K) ? 1.f : 0.f)
        : (PC->IsInputKeyDown(EKeys::W) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::S) ? 1.f : 0.f);
    float Right = bGuest
        ? (PC->IsInputKeyDown(EKeys::L) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::J) ? 1.f : 0.f)
        : (PC->IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::A) ? 1.f : 0.f);
    Forward = FMath::Clamp(Forward + ApplyDeadzone(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY)), -1.f, 1.f);
    Right = FMath::Clamp(Right + ApplyDeadzone(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX)), -1.f, 1.f);

    const float Scale = GetDefault<UInputSettings>()->bEnableLegacyInputScales ? 2.5f : 1.0f;
    const bool bAirborneFlight = MountedWyrm != nullptr && !bNearGroundWhileMounted && FlightSpeed >= 200.f;
    if (bAirborneFlight)
    {
        if (Right != 0.f) AddControllerYawInput(Right * (75.f * TurnAgilityScale / Scale) * DeltaSeconds);
    }
    else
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

    float YawInput = ApplyDeadzone(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX));
    float PitchInput = ApplyDeadzone(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY));
    if (bGuest)
    {
        YawInput += (PC->IsInputKeyDown(EKeys::Right) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::Left) ? 1.f : 0.f);
        PitchInput += (PC->IsInputKeyDown(EKeys::Up) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::Down) ? 1.f : 0.f);
    }
    YawInput = FMath::Clamp(YawInput, -1.f, 1.f);
    PitchInput = FMath::Clamp(PitchInput, -1.f, 1.f);
    if (YawInput != 0.f) AddControllerYawInput(YawInput * (130.f * MouseSensitivity / Scale) * DeltaSeconds);
    if (PitchInput != 0.f) LookUp(PitchInput * (85.f / Scale) * DeltaSeconds);

#if WITH_EDITOR
    if (bHasSmokeMovePoint)
    {
        const FVector ToTarget = SmokeMovePoint - GetActorLocation();
        if (ToTarget.Size2D() > 65.0)
        {
            const FVector Dir = FVector(ToTarget.X, ToTarget.Y, 0.0).GetSafeNormal();
            if (!bAirborneFlight)
            {
                AddMovementInput(Dir, 1.f);
            }
            const FRotator CurrentRot = PC->GetControlRotation();
            const float NewYaw = FMath::FixedTurn(CurrentRot.Yaw, Dir.Rotation().Yaw, 360.f * DeltaSeconds);
            PC->SetControlRotation(FRotator(CurrentRot.Pitch, NewYaw, CurrentRot.Roll));
        }
    }
    else if (SmokeMoveTarget.IsValid())
    {
        const FVector ToTarget = SmokeMoveTarget->GetActorLocation() - GetActorLocation();
        if (ToTarget.Size2D() > 135.0)
        {
            FVector Dir = FVector(ToTarget.X, ToTarget.Y, 0.0).GetSafeNormal();
            // Sidestep a partner standing directly on the line to the ball.
            for (TActorIterator<AReedPlayer> It(GetWorld()); It; ++It)
            {
                if (*It == this) continue;
                const FVector ToPartner = It->GetActorLocation() - GetActorLocation();
                const FVector ToPartner2D(ToPartner.X, ToPartner.Y, 0.0);
                const double PartnerDist = ToPartner2D.Size();
                if (PartnerDist > 1.0 && PartnerDist < 150.0 &&
                    FVector::DotProduct(ToPartner2D / PartnerDist, Dir) > 0.6)
                {
                    Dir = (Dir + FVector(-Dir.Y, Dir.X, 0.0)).GetSafeNormal();
                    break;
                }
            }
            AddMovementInput(Dir, 1.f);
            const FRotator CurrentRot = PC->GetControlRotation();
            const float NewYaw = FMath::FixedTurn(CurrentRot.Yaw, Dir.Rotation().Yaw, 360.f * DeltaSeconds);
            PC->SetControlRotation(FRotator(CurrentRot.Pitch, NewYaw, CurrentRot.Roll));
        }
    }
#endif
}

void AReedPlayer::Interact() { if (!bGameMenuOpen) { ActionAnimKind = 3; ActionAnimTimer = 0.34f; ServerPlay(EReedIntent::Interact); } }
void AReedPlayer::Retrieve() { if (!bGameMenuOpen) { ActionAnimKind = 3; ActionAnimTimer = 0.34f; ServerPlay(EReedIntent::Retrieve); } }
void AReedPlayer::ThrowBall() { if (!bGameMenuOpen) { ActionAnimKind = 1; ActionAnimTimer = 0.34f; ServerPlay(EReedIntent::Throw); } }
void AReedPlayer::Kick() { if (!bGameMenuOpen) { ActionAnimKind = 2; ActionAnimTimer = 0.34f; ServerPlay(EReedIntent::Kick); } }
void AReedPlayer::ToggleMat() { if (!bGameMenuOpen) ServerPlay(EReedIntent::Mat); }
void AReedPlayer::ToggleMount() { if (!bGameMenuOpen) ServerPlay(EReedIntent::Mount); }
void AReedPlayer::Dismount() { if (!bGameMenuOpen) ServerPlay(EReedIntent::Dismount); }
void AReedPlayer::ReturnToClearing() { ServerReturnToClearing(); }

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

void AReedPlayer::ServerReturnToClearing_Implementation()
{
    UWorld* World = GetWorld();
    if (!World || (Slot != 1 && Slot != 2)) return;
    const double Now = World->GetTimeSeconds();
    if (Now < NextReturnAt) return;
    NextReturnAt = Now + 0.5;

    if (MountedWyrm)
    {
        DismountWyrm();
    }
    if (UCharacterMovementComponent* Move = GetCharacterMovement())
    {
        Move->StopMovementImmediately();
        Move->SetMovementMode(MOVE_Walking);
    }
    const double Side = Slot == 2 ? 1.0 : -1.0;
    const FVector SpawnLoc(Side * 132.0, Side * 120.0, 100.0);
    const FRotator SpawnRot(0.0, Slot == 2 ? 180.0 : 0.0, 0.0);
    SetActorLocationAndRotation(SpawnLoc, SpawnRot, false, nullptr, ETeleportType::TeleportPhysics);
    ForceNetUpdate();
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

void AReedPlayer::KickOrGustSurge()
{
    if (bGameMenuOpen) return;
    if (MountedWyrm)
    {
        GustSurge();
    }
    else
    {
        Kick();
    }
}

void AReedPlayer::ThrowOrGustSurge()
{
    if (bGameMenuOpen) return;
    if (MountedWyrm)
    {
        GustSurge();
    }
    else
    {
        ThrowBall();
    }
}

void AReedPlayer::Wingbeat()
{
    if (bGameMenuOpen || !MountedWyrm) return;
    if (GetNetMode() == NM_Client && IsLocallyControlled())
    {
        ApplyFlightAction(EReedFlightAction::Wingbeat);
    }
    ServerFlightAction(EReedFlightAction::Wingbeat);
}

void AReedPlayer::GustSurge()
{
    if (bGameMenuOpen || !MountedWyrm) return;
    if (GetNetMode() == NM_Client && IsLocallyControlled())
    {
        ApplyFlightAction(EReedFlightAction::GustSurge);
    }
    ServerFlightAction(EReedFlightAction::GustSurge);
}

void AReedPlayer::ApplyFlightAction(EReedFlightAction Action)
{
    if (!MountedWyrm) return;
    UCharacterMovementComponent* Move = GetCharacterMovement();
    const FRotator AimRot = Controller ? Controller->GetControlRotation() : GetActorRotation();
    const FVector AimDir = AimRot.Vector().GetSafeNormal();
    FVector Aim2D(AimDir.X, AimDir.Y, 0.0);
    Aim2D = Aim2D.IsNearlyZero() ? GetActorForwardVector().GetSafeNormal2D() : Aim2D.GetSafeNormal();

    if (Action == EReedFlightAction::Wingbeat)
    {
        if (Vigor < 1.f) return;
        Vigor = FMath::Max(0.f, Vigor - 1.f);
        WingbeatVisualTimer = 0.45f;
        if (FlightSpeed < 200.f)
        {
            FlightSpeed = 1050.f;
            if (Move)
            {
                Move->SetMovementMode(MOVE_Flying);
                Move->Velocity = FVector(Aim2D.X * 1050.f, Aim2D.Y * 1050.f, 680.f);
            }
        }
        else
        {
            FlightSpeed = FMath::Max(FlightSpeed, 920.f);
            if (Move)
            {
                Move->Velocity.Z = FMath::Max(Move->Velocity.Z + 480.f, 480.f);
            }
        }
    }
    else if (Action == EReedFlightAction::GustSurge)
    {
        if (Vigor < 1.f) return;
        Vigor = FMath::Max(0.f, Vigor - 1.f);
        WingbeatVisualTimer = 0.35f;
        DashQuirkTimer = AReedWyrm::DashQuirkDuration;
        const FReedWyrmProfile Profile = MountedWyrm->GetProfile();
        const float MaxSpeed = 2200.f + (Profile.SpeedStat - 7) * 120.f;
        FlightSpeed = FMath::Clamp(FMath::Max(FlightSpeed, 1050.f) + 650.f, 1550.f, MaxSpeed);
        bTailwind = FlightSpeed >= 1350.f;
        if (Move)
        {
            Move->SetMovementMode(MOVE_Flying);
            Move->Velocity = AimDir * FlightSpeed;
        }
    }
}

void AReedPlayer::ServerFlightAction_Implementation(EReedFlightAction Action)
{
    if (!MountedWyrm) return;
    ApplyFlightAction(Action);
    ForceNetUpdate();
}

void AReedPlayer::CallWyrm()
{
    if (!bGameMenuOpen) ServerPlay(EReedIntent::CallWyrm);
}

void AReedPlayer::SoundHorn_Implementation()
{
    if (GetNetMode() == NM_DedicatedServer) return;
    HornPoseRemaining = 2.4f;
    Horn->SetVisibility(true, true);
    HornCall->Play();
    for (TActorIterator<AReedClearing> It(GetWorld()); It; ++It) It->OnHornHeard();
#if WITH_EDITOR
    UE_LOG(LogTemp, Display, TEXT("ReedTest horn p%d"), Slot);
#endif
}

void AReedPlayer::MountWyrm(AReedWyrm* Wyrm)
{
    if (MountedWyrm || !Wyrm || !Wyrm->TryMount(this)) return;
    MountedWyrm = Wyrm;
    MountBlendAlpha = 0.f;
    bSprinting = false;
    FlightSpeed = 0.f;
    FlightPitch = 0.f;
    Vigor = FMath::Max(Vigor, 2.f);
    bTailwind = false;
    BankAngle = 0.f;
    WingbeatVisualTimer = 0.f;
    DashQuirkTimer = 0.f;
    bHasLastAimYaw = false;
    bUseControllerRotationYaw = false;
    GetCharacterMovement()->SetMovementMode(MOVE_Flying);
    bHasFlightOverlayState = false;
    NextPlayAt = GetWorld()->GetTimeSeconds() + .25;
    ForceNetUpdate();
}

void AReedPlayer::MountNearestWyrm()
{
    AReedWyrm* Nearest = nullptr;
    double Best = 320.;
    for (TActorIterator<AReedWyrm> It(GetWorld()); It; ++It)
    {
        const double Distance = FVector::Dist2D(GetActorLocation(), It->GetActorLocation());
        if (Distance <= Best && It->CanMount(this))
        {
            Best = Distance;
            Nearest = *It;
        }
    }
    MountWyrm(Nearest);
}

void AReedPlayer::CompleteWyrmPickup(AReedWyrm* Wyrm)
{
    AReedGameMode* Mode = GetWorld()->GetAuthGameMode<AReedGameMode>();
    if (!Mode || !Wyrm || Mode->GetCallPartner(this) != Wyrm || MountedWyrm ||
        !GetCharacterMovement()->IsMovingOnGround() ||
        FVector::Dist2D(GetActorLocation(), Wyrm->GetActorLocation()) > 160.) return;

    // The rider may have picked something up after sounding the horn.
    TArray<AActor*> Attached;
    GetAttachedActors(Attached);
    for (const AActor* Item : Attached)
    {
        if (Item->IsA<AReedBall>() || Item->IsA<AReedMat>()) return;
    }
    MountWyrm(Wyrm);
#if WITH_EDITOR
    if (MountedWyrm) UE_LOG(LogTemp, Display, TEXT("ReedTest pickup p%d wyrm=%d"), Slot, Wyrm->Slot);
#endif
}

void AReedPlayer::ServerPlay_Implementation(EReedIntent Intent)
{
    const double Now = GetWorld()->GetTimeSeconds();
    AReedGameMode* Mode = GetWorld()->GetAuthGameMode<AReedGameMode>();
    if (!Mode || !Slot || Now < NextPlayAt) return;

    TActorIterator<AReedBall> Balls(GetWorld());
    AReedBall* Ball = Balls ? *Balls : nullptr;

    AReedMat* HeldMat = nullptr;
    for (TActorIterator<AReedMat> It(GetWorld()); It; ++It)
    {
        if (It->GetHolder() == this)
        {
            HeldMat = *It;
            break;
        }
    }

    if (Intent == EReedIntent::CallWyrm)
    {
        if (MountedWyrm || HeldMat || (Ball && Ball->GetHolder() == this) || Now < NextCallAt) return;
        AReedWyrm* Partner = Mode->GetCallPartner(this);
        if (Partner && Partner->TrySummon(this))
        {
            NextCallAt = Now + 10.;
            NextPlayAt = Now + 2.4;
            SoundHorn();
        }
        return;
    }

    if (Intent == EReedIntent::Dismount)
    {
        if (MountedWyrm)
        {
            DismountWyrm();
            NextPlayAt = Now + .25;
        }
        return;
    }

    if (Intent == EReedIntent::Interact)
    {
        if (MountedWyrm)
        {
            if (Mode->TryGather(this)) NextPlayAt = Now + .25;
            return;
        }
        if (HeldMat)
        {
            if (HeldMat->TryPlace(this)) NextPlayAt = Now + .25;
            return;
        }
        if (Ball && Ball->GetHolder() == this)
        {
            return;
        }
        if (Ball && Ball->TryRetrieve(this))
        {
            NextPlayAt = Now + .25;
            Mode->OnPlay(Slot, TEXT("retrieve"), Ball);
            return;
        }
        if (Mode->TryWeave(this) || Mode->TryGather(this))
        {
            NextPlayAt = Now + .25;
            return;
        }
        AReedMat* NearestMat = nullptr;
        double BestMatDist = 230.0;
        for (TActorIterator<AReedMat> It(GetWorld()); It; ++It)
        {
            if (It->GetHolder()) continue;
            const double Dist = FVector::Dist2D(GetActorLocation(), It->GetActorLocation());
            if (Dist <= BestMatDist)
            {
                BestMatDist = Dist;
                NearestMat = *It;
            }
        }
        if (NearestMat && NearestMat->TryPickUp(this))
        {
            NextPlayAt = Now + .25;
            return;
        }
        MountNearestWyrm();
        return;
    }

    if (Intent == EReedIntent::Mount)
    {
        if (MountedWyrm)
        {
            DismountWyrm();
            NextPlayAt = Now + .25;
            return;
        }
        if ((Ball && Ball->GetHolder() == this) || HeldMat != nullptr)
        {
            return;
        }
        MountNearestWyrm();
        return;
    }

    if (MountedWyrm || !Ball) return;

    if (Intent == EReedIntent::Mat)
    {
        bool bHandled = false;
        if (HeldMat)
        {
            bHandled = HeldMat->TryPlace(this);
        }
        else if (Ball->GetHolder() != this)
        {
            AReedMat* NearestMat = nullptr;
            double BestDist = 230.0;
            for (TActorIterator<AReedMat> It(GetWorld()); It; ++It)
            {
                if (It->GetHolder()) continue;
                const double Dist = FVector::Dist2D(GetActorLocation(), It->GetActorLocation());
                if (Dist <= BestDist)
                {
                    BestDist = Dist;
                    NearestMat = *It;
                }
            }
            if (NearestMat) bHandled = NearestMat->TryPickUp(this);
        }
        if (bHandled) NextPlayAt = Now + .25;
        return;
    }

    const TCHAR* Action = nullptr;
    switch (Intent)
    {
    case EReedIntent::Retrieve:
        if (!HeldMat)
        {
            if (Ball->TryRetrieve(this))
            {
                Action = TEXT("retrieve");
            }
            else if (Mode->TryGather(this))
            {
                NextPlayAt = Now + .25;
                return;
            }
        }
        break;
    case EReedIntent::Throw:
        if (Ball->TryThrow(this, Mode->GetBasket())) Action = TEXT("throw");
        break;
    case EReedIntent::Kick:
        if (Ball->TryKick(this)) Action = TEXT("kick");
        break;
    default:
        break;
    }
    if (Action)
    {
        NextPlayAt = Now + .25;
        Mode->OnPlay(Slot, Action, Ball);
    }
}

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
