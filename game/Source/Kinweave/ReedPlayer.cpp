#include "ReedPlayer.h"

#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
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

    LeftArm = CreateDefaultSubobject<USceneComponent>(TEXT("LeftArm"));
    LeftArm->SetupAttachment(RiderBody);
    LeftArm->SetRelativeLocation(FVector(4.0, -30.0, 26.0));

    RightArm = CreateDefaultSubobject<USceneComponent>(TEXT("RightArm"));
    RightArm->SetupAttachment(RiderBody);
    RightArm->SetRelativeLocation(FVector(4.0, 30.0, 26.0));

    LeftLeg = CreateDefaultSubobject<USceneComponent>(TEXT("LeftLeg"));
    LeftLeg->SetupAttachment(RiderBody);
    LeftLeg->SetRelativeLocation(FVector(0.0, -14.0, -24.0));

    RightLeg = CreateDefaultSubobject<USceneComponent>(TEXT("RightLeg"));
    RightLeg->SetupAttachment(RiderBody);
    RightLeg->SetRelativeLocation(FVector(0.0, 14.0, -24.0));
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
    if (Tunic)
    {
        const FLinearColor Color = Slot == 1 ? FLinearColor(.85f,.17f,.045f) : FLinearColor(.02f,.38f,.34f);
        Tunic->SetColorParameterValueOnMaterials(TEXT("Color"), Color);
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

    float TargetRiderPitch = 0.f;
    float TargetRiderRoll = 0.f;
    float TargetLeftArmPitch = 0.f;
    float TargetRightArmPitch = 0.f;
    float TargetArmYaw = 0.f;
    float TargetLeftLegPitch = 0.f;
    float TargetRightLegPitch = 0.f;
    float TargetLegRoll = 0.f;
    FVector QuirkOffset = FVector::ZeroVector;
    FQuat QuirkQuat = FQuat::Identity;

    if (MountedWyrm)
    {
        MountBlendAlpha = FMath::Clamp(MountBlendAlpha + DeltaSeconds / 0.22f, 0.f, 1.f);
        const bool bGlidingFast = bTailwind && FlightSpeed >= 1350.f;
        // UE pitch sign: negative pitch leans torso (+Z) forward toward +X.
        TargetRiderPitch = (bGlidingFast ? -28.f : -16.f) + FlightPitch * 0.55f;
        TargetRiderRoll = BankAngle * 0.55f;
        // Reach forward gripping the wyrm neck and tuck bent legs cleanly beside the saddle.
        TargetLeftArmPitch = 58.f;
        TargetRightArmPitch = 58.f;
        TargetArmYaw = 12.f;
        TargetLeftLegPitch = 56.f;
        TargetRightLegPitch = 56.f;
        // UE roll sign: +Roll splays left leg (-Y) outward; -Roll splays right leg (+Y) outward.
        TargetLegRoll = 34.f;

        if (DashQuirkTimer > 0.f)
        {
            AReedWyrm::ComputeDashQuirk(
                MountedWyrm->GetProfile().DashQuirk, DashQuirkTimer, QuirkOffset, QuirkQuat);
        }
    }
    else
    {
        MountBlendAlpha = 1.f;
        const float GroundSpeed = GetVelocity().Size2D();
        const bool bFalling = GetCharacterMovement() && GetCharacterMovement()->IsFalling();
        if (bFalling)
        {
            TargetLeftLegPitch = 18.f;
            TargetRightLegPitch = -14.f;
            TargetLeftArmPitch = -22.f;
            TargetRightArmPitch = -22.f;
        }
        else if (GroundSpeed > 15.f)
        {
            const float RateScale = bSprinting ? 1.25f : 1.0f;
            WalkPhase += DeltaSeconds * FMath::Clamp(GroundSpeed / 120.f, 2.f, 10.f) * RateScale;
            const float SwingAmp = FMath::Clamp(GroundSpeed / 460.f, 0.f, 1.2f);
            const float LegSwing = FMath::Sin(WalkPhase) * 32.f * SwingAmp;
            const float ArmSwing = -FMath::Sin(WalkPhase) * 28.f * SwingAmp;
            TargetLeftLegPitch = LegSwing;
            TargetRightLegPitch = -LegSwing;
            TargetLeftArmPitch = ArmSwing;
            TargetRightArmPitch = -ArmSwing;
            if (bSprinting)
            {
                TargetRiderPitch = -10.f;
            }
        }
        if (LandingDipTimer > 0.f)
        {
            const float Dip = FMath::Sin((LandingDipTimer / 0.22f) * PI);
            TargetLeftLegPitch = FMath::Lerp(TargetLeftLegPitch, 22.f, Dip);
            TargetRightLegPitch = FMath::Lerp(TargetRightLegPitch, 22.f, Dip);
        }
    }

    const float InterpSpeed = MountedWyrm ? 10.f : 12.f;
    CurrentRiderPitch = FMath::FInterpTo(CurrentRiderPitch, TargetRiderPitch, DeltaSeconds, InterpSpeed);
    CurrentRiderRoll = FMath::FInterpTo(CurrentRiderRoll, TargetRiderRoll, DeltaSeconds, InterpSpeed);
    CurrentLeftArmPitch = FMath::FInterpTo(CurrentLeftArmPitch, TargetLeftArmPitch, DeltaSeconds, InterpSpeed);
    CurrentRightArmPitch = FMath::FInterpTo(CurrentRightArmPitch, TargetRightArmPitch, DeltaSeconds, InterpSpeed);
    CurrentArmYaw = FMath::FInterpTo(CurrentArmYaw, TargetArmYaw, DeltaSeconds, InterpSpeed);
    CurrentLeftLegPitch = FMath::FInterpTo(CurrentLeftLegPitch, TargetLeftLegPitch, DeltaSeconds, InterpSpeed);
    CurrentRightLegPitch = FMath::FInterpTo(CurrentRightLegPitch, TargetRightLegPitch, DeltaSeconds, InterpSpeed);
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
        RiderBody->SetRelativeLocation(FVector(0.0, 0.0, DipZ));
        RiderBody->SetRelativeRotation(FRotator(CurrentRiderPitch, 0.f, CurrentRiderRoll));
    }

    if (LeftArm)
    {
        LeftArm->SetRelativeRotation(FRotator(CurrentLeftArmPitch, CurrentArmYaw, 0.f));
    }
    if (RightArm)
    {
        RightArm->SetRelativeRotation(FRotator(CurrentRightArmPitch, -CurrentArmYaw, 0.f));
    }
    if (LeftLeg)
    {
        LeftLeg->SetRelativeRotation(FRotator(CurrentLeftLegPitch, 0.f, CurrentLegRoll));
    }
    if (RightLeg)
    {
        RightLeg->SetRelativeRotation(FRotator(CurrentRightLegPitch, 0.f, -CurrentLegRoll));
    }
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
    auto PartOn = [this](USceneComponent* Parent, FVector At, FVector Size, FLinearColor Tint)
    {
        return ReedShapes::Part(this, Parent, TEXT("Sphere"), At, Size / 100., Tint);
    };
    const FLinearColor Bark(.14f,.065f,.045f);
    const FLinearColor Flax(.96f,.71f,.34f);
    Tunic = PartOn(RiderBody, {0,0,6}, {51,64,92}, Flax);
    OnRep_Slot();
    PartOn(RiderBody, {0,0,55}, {47,46,49}, Bark);
    PartOn(RiderBody, {0,0,38}, {56,64,19}, Flax);
    PartOn(RiderBody, {-3,0,69}, {72,77,11}, Flax);
    PartOn(RiderBody, {-3,0,75}, {48,51,23}, Flax);
    for (double Side : {-1., 1.})
    {
        PartOn(RiderBody, {21,Side*9,56}, {6,6,9}, Flax);
        USceneComponent* ArmPivot = Side < 0 ? LeftArm.Get() : RightArm.Get();
        USceneComponent* LegPivot = Side < 0 ? LeftLeg.Get() : RightLeg.Get();
        PartOn(ArmPivot, {3,Side*1,-19}, {21,19,51}, Bark);
        PartOn(ArmPivot, {6,Side*1,-40}, {18,17,16}, Flax);
        PartOn(LegPivot, {0,0,-27}, {21,22,66}, Bark);
        PartOn(LegPivot, {6,0,-54}, {36,24,18}, Bark);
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

void AReedPlayer::Interact() { if (!bGameMenuOpen) ServerPlay(EReedIntent::Interact); }
void AReedPlayer::Retrieve() { if (!bGameMenuOpen) ServerPlay(EReedIntent::Retrieve); }
void AReedPlayer::ThrowBall() { if (!bGameMenuOpen) ServerPlay(EReedIntent::Throw); }
void AReedPlayer::Kick() { if (!bGameMenuOpen) ServerPlay(EReedIntent::Kick); }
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
        AReedWyrm* NearestWyrm = nullptr;
        double BestWyrmDist = 320.0;
        for (TActorIterator<AReedWyrm> It(GetWorld()); It; ++It)
        {
            if (It->GetRider()) continue;
            const double Dist = FVector::Dist2D(GetActorLocation(), It->GetActorLocation());
            if (Dist <= BestWyrmDist)
            {
                BestWyrmDist = Dist;
                NearestWyrm = *It;
            }
        }
        if (NearestWyrm && NearestWyrm->TryMount(this))
        {
            MountedWyrm = NearestWyrm;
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
            if (UCharacterMovementComponent* Move = GetCharacterMovement())
            {
                Move->SetMovementMode(MOVE_Flying);
            }
            bHasFlightOverlayState = false;
            NextPlayAt = Now + .25;
            ForceNetUpdate();
        }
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
        AReedWyrm* NearestWyrm = nullptr;
        double BestDist = 320.0;
        for (TActorIterator<AReedWyrm> It(GetWorld()); It; ++It)
        {
            if (It->GetRider()) continue;
            const double Dist = FVector::Dist2D(GetActorLocation(), It->GetActorLocation());
            if (Dist <= BestDist)
            {
                BestDist = Dist;
                NearestWyrm = *It;
            }
        }
        if (NearestWyrm && NearestWyrm->TryMount(this))
        {
            MountedWyrm = NearestWyrm;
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
            if (UCharacterMovementComponent* Move = GetCharacterMovement())
            {
                Move->SetMovementMode(MOVE_Flying);
            }
            bHasFlightOverlayState = false;
            NextPlayAt = Now + .25;
            ForceNetUpdate();
        }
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
