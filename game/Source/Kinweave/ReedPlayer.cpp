#include "ReedPlayer.h"

#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/InputComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"
#include "ProceduralMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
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
#include "ReedCameraRig.h"
#include "ReedClearing.h"
#include "ReedControlsOverlay.h"
#include "ReedCreature.h"
#include "ReedBasket.h"
#include "ReedForage.h"
#include "ReedInstrument.h"
#include "ReedJam.h"
#include "ReedLocomotion.h"
#include "Widgets/SWindow.h"
#include "ReedMat.h"
#include "ReedSettings.h"
#include "ReedWyrm.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"
#include "ReedGameMode.h"
#include "ReedShapes.h"
#include "ReedVrykulAnimInstance.h"

namespace
{
    constexpr float HornVolume = .48f;
}

AReedPlayer::AReedPlayer(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer.SetDefaultSubobjectClass<UReedLocomotion>(ACharacter::CharacterMovementComponentName))
{
    bReplicates = true;
    bUseControllerRotationYaw = false; // UReedLocomotion turns the body.
    PrimaryActorTick.bCanEverTick = true;

    CameraRig = CreateDefaultSubobject<UReedCameraRig>(TEXT("CameraRig"));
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
    DrawnRoot = CreateDefaultSubobject<USceneComponent>(TEXT("DrawnRoot"));
    DrawnRoot->SetupAttachment(GetRootComponent());
    RiderBody->SetupAttachment(DrawnRoot);

    if (USkeletalMeshComponent* Skel = GetMesh())
    {
        Skel->SetupAttachment(RiderBody);
        Skel->SetRelativeLocation(FVector(0.0, 0.0, -88.0));
        Skel->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
        Skel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Skel->SetCastShadow(true);
        Skel->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    }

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
    DOREPLIFETIME_CONDITION(AReedPlayer, bSprinting, COND_SkipOwner); // The owner predicts it.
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
    BuildVrykulVisuals();
    const FLinearColor Color = Slot == 1 ? FLinearColor(.78f, .22f, .12f) : FLinearColor(.20f, .44f, .52f);
    if (CloakMesh)
    {
        CloakMesh->SetColorParameterValueOnMaterials(TEXT("Color"), Color * 0.85f);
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
    if (MountedWyrm)
    {
        // Flight starts facing the camera.
        if (IsLocallyControlled()) SetActorRotation(FRotator(0.f, GetControlRotation().Yaw, 0.f));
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

    EReedHudInstrument Instrument = EReedHudInstrument::None;
    if (const AReedInstrument* Held = GetHeldInstrument())
    {
        Instrument = Held->GetKind() == EReedInstrumentKind::Flute ? EReedHudInstrument::Flute : EReedHudInstrument::Drum;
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
        bDiscoveredThermal != bLastOverlayThermal ||
        static_cast<uint8>(Instrument) != LastOverlayInstrument;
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
    LastOverlayInstrument = static_cast<uint8>(Instrument);

    FReedHudState State;
    State.PlayerSlot = (Slot == 2) ? 2 : 1;
    State.bUseSplitScreenKeys = IsSplitScreenGuest();
    State.Instrument = Instrument;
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
            if (AReedInstrument* Instrument = Cast<AReedInstrument>(Actor)) Instrument->DropIfHeldBy(this);
        }
    }
    Super::UnPossessed();
}

void AReedPlayer::BeginPlay()
{
    Super::BeginPlay();
#if WITH_EDITOR
    if (GetNetMode() == NM_Client && FParse::Param(FCommandLine::Get(), TEXT("ReedCloseWindow")))
    {
        FTimerHandle CloseTimer;
        GetWorldTimerManager().SetTimer(CloseTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            if (TSharedPtr<SWindow> Window = GetWorld()->GetGameViewport()->GetWindow()) Window->RequestDestroyWindow();
        }), 3.f, false);
    }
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
    PartOn(Horn, {51,0,15}, {22,22,3}, Gold, EReedMaterialPreset::VrykulBronze, TEXT("Cylinder"), FRotator(-51,0,0));
    PartOn(Horn, {52.2,0,16}, {18,18,1}, DarkBoot, EReedMaterialPreset::VrykulLeather, TEXT("Cylinder"), FRotator(-51,0,0));
    PartOn(Horn, {29,0,0}, {11,11,4}, Gold, EReedMaterialPreset::VrykulBronze, TEXT("Cylinder"), FRotator(-70,0,0));
    Horn->SetVisibility(false, true);

    BuildVrykulVisuals();
}

void AReedPlayer::BuildVrykulVisuals()
{
    if (Slot <= 0 || BuiltVisualSlot == Slot || GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender())
    {
        return;
    }
    USkeletalMeshComponent* Skel = GetMesh();
    if (!Skel) return;

    const bool bWarrior = (Slot == 1);
    const TCHAR* MeshPath = bWarrior
        ? TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")
        : TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple");
    USkeletalMesh* SkelMesh = LoadObject<USkeletalMesh>(nullptr, MeshPath);
    if (!SkelMesh)
    {
        UE_LOG(LogTemp, Error, TEXT("BuildVrykulVisuals: failed to load %s"), MeshPath);
        return;
    }
    BuiltVisualSlot = Slot;

    const FVector MeshScale = bWarrior ? FVector(1.08, 1.14, 1.07) : FVector(1.02, 1.04, 1.05);
    Skel->SetSkeletalMesh(SkelMesh);
    Skel->SetRelativeScale3D(MeshScale);
    Skel->SetAnimInstanceClass(UReedVrykulAnimInstance::StaticClass());
    // Pose after this frame's gait, or the feet trail the ground by a frame.
    Skel->AddTickPrerequisiteActor(this);
    Skel->HideBoneByName(TEXT("head"), PBO_None);

    // Override UE mannequin materials with Vrykul hammered steel, oiled leather & clan tunics.
    if (bWarrior)
    {
        ReedShapes::ApplyPreset(Skel, 0, FLinearColor(0.46f, 0.50f, 0.56f), EReedMaterialPreset::VrykulSteel, 3.f);
        ReedShapes::ApplyPreset(Skel, 1, FLinearColor(0.56f, 0.24f, 0.18f), EReedMaterialPreset::VrykulLeather, 3.f);
    }
    else
    {
        ReedShapes::ApplyPreset(Skel, 0, FLinearColor(0.28f, 0.36f, 0.52f), EReedMaterialPreset::NorseTunic, 3.f);
        ReedShapes::ApplyPreset(Skel, 1, FLinearColor(0.58f, 0.38f, 0.26f), EReedMaterialPreset::VrykulLeather, 3.f);
    }

    const FReferenceSkeleton& RefSkel = SkelMesh->GetRefSkeleton();
    auto GetRefBoneActor = [&](FName BoneName) -> FTransform
    {
        const FTransform MeshToActor(FRotator(0.f, -90.f, 0.f), FVector(0.0, 0.0, -88.0), MeshScale);
        const int32 BoneIdx = RefSkel.FindBoneIndex(BoneName);
        if (BoneIdx == INDEX_NONE) return FTransform::Identity;
        FTransform BoneCS = FTransform::Identity;
        for (int32 i = BoneIdx; i != INDEX_NONE; i = RefSkel.GetParentIndex(i))
        {
            BoneCS = BoneCS * RefSkel.GetRefBonePose()[i];
        }
        return BoneCS * MeshToActor;
    };

    auto MakeBoneAnchor = [&](FName BoneName, FVector ActorPos, FRotator ActorRot) -> USceneComponent*
    {
        USceneComponent* Anchor = NewObject<USceneComponent>(this);
        Anchor->AttachToComponent(Skel, FAttachmentTransformRules::KeepRelativeTransform, BoneName);
        const FTransform BoneInActor = GetRefBoneActor(BoneName);
        const FTransform Desired(ActorRot, ActorPos, FVector::OneVector);
        const FTransform Rel = Desired.GetRelativeTransform(BoneInActor);
        Anchor->SetRelativeLocation(Rel.GetLocation());
        Anchor->SetRelativeRotation(Rel.GetRotation().Rotator());
        // Counter-scale so procedural attachments remain exact world-cm dimensions.
        Anchor->SetRelativeScale3D(FVector(1.0 / MeshScale.X, 1.0 / MeshScale.Y, 1.0 / MeshScale.Z));
        Anchor->RegisterComponent();
        return Anchor;
    };

    const FLinearColor ClanTint = bWarrior ? FLinearColor(0.76f, 0.22f, 0.14f) : FLinearColor(0.22f, 0.34f, 0.50f);
    const FLinearColor FurColor = bWarrior ? FLinearColor(0.72f, 0.66f, 0.58f) : FLinearColor(0.80f, 0.74f, 0.66f);
    const FLinearColor Bronze(0.88f, 0.68f, 0.30f);
    const FLinearColor Steel(0.56f, 0.62f, 0.70f);
    const FLinearColor Leather(0.46f, 0.30f, 0.20f);

    // 1. Sculpted Vrykul Head (King Ymiron horned warrior or hooded/braided shieldmaiden) + Horn anchor
    const FVector HeadLoc = GetRefBoneActor(TEXT("head")).GetLocation() + FVector(0.0, 0.0, bWarrior ? 9.5 : 8.5);
    const FVector SpineLoc = GetRefBoneActor(TEXT("spine_03")).GetLocation();
    const FVector PelvisLoc = GetRefBoneActor(TEXT("pelvis")).GetLocation();

    USceneComponent* HeadAnchor = MakeBoneAnchor(TEXT("head"), HeadLoc, FRotator::ZeroRotator);
    ReedShapes::VrykulHead(this, HeadAnchor, FVector::ZeroVector, FRotator::ZeroRotator, bWarrior);
    if (Horn)
    {
        Horn->AttachToComponent(HeadAnchor, FAttachmentTransformRules::KeepRelativeTransform);
        Horn->SetRelativeLocation(FVector(13.0, 0.0, -2.5));
        Horn->SetRelativeRotation(FRotator::ZeroRotator);
    }
    if (HornCall)
    {
        HornCall->AttachToComponent(HeadAnchor, FAttachmentTransformRules::KeepRelativeTransform);
        HornCall->SetRelativeLocation(FVector::ZeroVector);
    }

    // 2. Torso: layered Arctic wolf-fur mantle, twin bronze cloak brooches, draped cloak & back shield / quiver
    USceneComponent* SpineAnchor = MakeBoneAnchor(TEXT("spine_03"), SpineLoc, FRotator::ZeroRotator);
    // Shaggy wolf-fur shoulder mantle wrapping upper collar & back
    for (int32 f = -2; f <= 2; ++f)
    {
        const float Yaw = f * 24.f;
        ReedShapes::TexturedPart(this, SpineAnchor, TEXT("Sphere"),
            FVector(-5.f - FMath::Abs(f) * 1.5f, f * 10.5f, 19.f),
            FVector(0.24f, 0.24f, 0.14f), FurColor, EReedMaterialPreset::WolfFur, 1.8f,
            FRotator(0.f, Yaw, f * 8.f));
    }
    // Twin circular bronze Viking cloak brooches on upper chest
    for (double Side : { -1.0, 1.0 })
    {
        ReedShapes::TexturedPart(this, SpineAnchor, TEXT("Cylinder"),
            FVector(14.f, Side * 11.5f, 15.f),
            FVector(0.085f, 0.085f, 0.030f), Bronze, EReedMaterialPreset::VrykulBronze, 1.f,
            FRotator(78.f, static_cast<float>(Side * 18.f), 0.f));
    }
    // Attach CloakPivot as a CHILD of CloakBaseAnchor so actor-space pitch flutter stays aligned straight down the back!
    if (CloakPivot)
    {
        USceneComponent* CloakBaseAnchor = MakeBoneAnchor(TEXT("spine_03"), SpineLoc + FVector(-14.f, 0.f, 16.f), FRotator::ZeroRotator);
        CloakPivot->AttachToComponent(CloakBaseAnchor, FAttachmentTransformRules::KeepRelativeTransform);
        CloakPivot->SetRelativeLocation(FVector::ZeroVector);
        CloakPivot->SetRelativeRotation(FRotator(-8.f, 0.f, 0.f));
        CloakPivot->SetRelativeScale3D(FVector::OneVector);
        CloakMesh = ReedShapes::DrapedCloak(this, CloakPivot, FVector::ZeroVector, FRotator::ZeroRotator,
            bWarrior ? 44.f : 38.f, bWarrior ? 72.f : 62.f, bWarrior ? 88.f : 78.f, 18.f,
            ClanTint, EReedMaterialPreset::NorseTunic,
            FLinearColor(1.0f, 0.98f, 0.94f), FLinearColor(0.56f, 0.50f, 0.46f));

        if (bWarrior)
        {
            // Heavy Norse round shield strapped flat on the warrior's cloak back
            ReedShapes::TexturedPart(this, CloakPivot, TEXT("Cylinder"), FVector(-12, 3, -24),
                FVector(0.54, 0.54, 0.055), Leather, EReedMaterialPreset::VrykulLeather, 1.6f, FRotator(90.f, 0.f, 0.f));
            ReedShapes::TexturedPart(this, CloakPivot, TEXT("Cylinder"), FVector(-11.5, 3, -24),
                FVector(0.58, 0.58, 0.036), Bronze, EReedMaterialPreset::VrykulBronze, 1.4f, FRotator(90.f, 0.f, 0.f));
            ReedShapes::TexturedPart(this, CloakPivot, TEXT("Sphere"), FVector(-15.5, 3, -24),
                FVector(0.08, 0.16, 0.16), Steel, EReedMaterialPreset::VrykulSteel, 1.f);
        }
        else
        {
            // Fletched Norse hunting quiver + compact buckler for the Shieldmaiden/Huntress
            ReedShapes::TexturedPart(this, CloakPivot, TEXT("Cylinder"), FVector(-10, -10, -16),
                FVector(0.11, 0.11, 0.46), Leather, EReedMaterialPreset::VrykulLeather, 1.4f, FRotator(12.f, 0.f, -24.f));
            for (int32 a = -1; a <= 1; ++a)
            {
                ReedShapes::TexturedPart(this, CloakPivot, TEXT("Cylinder"), FVector(-10 + a * 2.f, -15 + a * 3.f, 8),
                    FVector(0.018, 0.018, 0.22), FLinearColor(0.84f, 0.72f, 0.50f), EReedMaterialPreset::TreeBark, 1.f, FRotator(12.f, 0.f, -24.f));
                ReedShapes::TexturedPart(this, CloakPivot, TEXT("Cube"), FVector(-10 + a * 2.f, -19 + a * 3.f, 16),
                    FVector(0.02, 0.055, 0.085), FLinearColor(0.92f, 0.90f, 0.84f), EReedMaterialPreset::WolfFur, 1.f, FRotator(12.f, 0.f, -24.f));
            }
            ReedShapes::TexturedPart(this, CloakPivot, TEXT("Cylinder"), FVector(-11, 10, -28),
                FVector(0.36, 0.36, 0.045), Leather, EReedMaterialPreset::VrykulLeather, 1.4f, FRotator(90.f, 0.f, 0.f));
            ReedShapes::TexturedPart(this, CloakPivot, TEXT("Cylinder"), FVector(-10.5, 10, -28),
                FVector(0.39, 0.39, 0.030), Bronze, EReedMaterialPreset::VrykulBronze, 1.2f, FRotator(90.f, 0.f, 0.f));
            ReedShapes::TexturedPart(this, CloakPivot, TEXT("Sphere"), FVector(-13.5, 10, -28),
                FVector(0.06, 0.11, 0.11), Steel, EReedMaterialPreset::VrykulSteel, 1.f);
        }
    }

    // 3. Sculpted Vrykul shoulder pauldrons mounted squarely on spine_03 (like WoW, never flipping with arm hang!)
    for (double Side : { -1.0, 1.0 })
    {
        ReedShapes::VrykulPauldron(this, SpineAnchor,
            FVector(0.f, static_cast<float>(Side) * (bWarrior ? 20.f : 15.f), bWarrior ? 15.f : 14.f),
            FRotator::ZeroRotator, static_cast<float>(Side), bWarrior);
    }

    // 4. Vrykul war-belt, large antique-bronze medallion buckle & layered tassets
    USceneComponent* PelvisAnchor = MakeBoneAnchor(TEXT("pelvis"), PelvisLoc, FRotator::ZeroRotator);
    ReedShapes::VrykulBeltAndTassets(this, PelvisAnchor, FVector::ZeroVector, FRotator::ZeroRotator, bWarrior, ClanTint);

    // 5. Forearm leather & bronze vambraces + wolf-fur cuffs
    for (int32 i = 0; i < 2; ++i)
    {
        const FName LowBone = (i == 0) ? TEXT("lowerarm_l") : TEXT("lowerarm_r");
        const FName HandBone = (i == 0) ? TEXT("hand_l") : TEXT("hand_r");
        const FVector MidArm = FMath::Lerp(GetRefBoneActor(LowBone).GetLocation(), GetRefBoneActor(HandBone).GetLocation(), 0.52f);
        USceneComponent* VamAnchor = MakeBoneAnchor(LowBone, MidArm, FRotator::ZeroRotator);
        ReedShapes::TexturedPart(this, VamAnchor, TEXT("Cylinder"), FVector::ZeroVector,
            FVector(0.115f, 0.115f, 0.19f), Leather, EReedMaterialPreset::VrykulLeather, 1.8f);
        ReedShapes::TexturedPart(this, VamAnchor, TEXT("Cylinder"), FVector(0.f, 0.f, 7.f),
            FVector(0.128f, 0.128f, 0.045f), FurColor, EReedMaterialPreset::WolfFur, 1.4f);
        ReedShapes::TexturedPart(this, VamAnchor, TEXT("Cylinder"), FVector(0.f, 0.f, -5.f),
            FVector(0.124f, 0.124f, 0.036f), Bronze, EReedMaterialPreset::VrykulBronze, 1.2f);
    }

    // 6. Sculpted steel knee cops, wolf-fur boot cuffs & leather Viking greaves
    for (int32 i = 0; i < 2; ++i)
    {
        const FName CalfBone = (i == 0) ? TEXT("calf_l") : TEXT("calf_r");
        const FName FootBone = (i == 0) ? TEXT("foot_l") : TEXT("foot_r");
        const FVector CalfPos = GetRefBoneActor(CalfBone).GetLocation();
        const FVector FootPos = GetRefBoneActor(FootBone).GetLocation();
        USceneComponent* KneeAnchor = MakeBoneAnchor(CalfBone, CalfPos + FVector(6.f, 0.f, 0.f), FRotator::ZeroRotator);
        ReedShapes::TexturedPart(this, KneeAnchor, TEXT("Sphere"), FVector::ZeroVector,
            FVector(0.08f, 0.12f, 0.13f), Steel, EReedMaterialPreset::VrykulSteel, 1.2f);
        USceneComponent* BootAnchor = MakeBoneAnchor(CalfBone, FMath::Lerp(CalfPos, FootPos, 0.45f), FRotator::ZeroRotator);
        ReedShapes::TexturedPart(this, BootAnchor, TEXT("Cylinder"), FVector(0.f, 0.f, 9.f),
            FVector(0.185f, 0.185f, 0.09f), FurColor, EReedMaterialPreset::WolfFur, 1.6f);
        ReedShapes::TexturedPart(this, BootAnchor, TEXT("Cylinder"), FVector(0.f, 0.f, -4.f),
            FVector(0.160f, 0.160f, 0.24f), Leather, EReedMaterialPreset::VrykulLeather, 2.f);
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
    Input->BindKey(EKeys::Gamepad_RightShoulder, IE_Released, this, &AReedPlayer::ThrowReleased);
    Input->BindKey(EKeys::Gamepad_RightTrigger, IE_Pressed, this, &AReedPlayer::ThrowOrGustSurge);
    Input->BindKey(EKeys::Gamepad_RightTrigger, IE_Released, this, &AReedPlayer::ThrowReleased);
    Input->BindKey(EKeys::Gamepad_FaceButton_Right, IE_Pressed, this, &AReedPlayer::KickOrGustSurge);
    Input->BindKey(EKeys::Gamepad_FaceButton_Right, IE_Released, this, &AReedPlayer::KickReleased);
    Input->BindKey(EKeys::Gamepad_LeftShoulder, IE_Pressed, this, &AReedPlayer::KickOrGustSurge);
    Input->BindKey(EKeys::Gamepad_LeftShoulder, IE_Released, this, &AReedPlayer::KickReleased);
    Input->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Pressed, this, &AReedPlayer::JumpOrWingbeatPressed);
    Input->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Released, this, &AReedPlayer::JumpOrWingbeatReleased);
    Input->BindKey(EKeys::Gamepad_LeftThumbstick, IE_Pressed, this, &AReedPlayer::ToggleGamepadSprint);
    if (IsSplitScreenGuest())
    {
        Input->BindKey(EKeys::U, IE_Pressed, this, &AReedPlayer::Interact);
        Input->BindKey(EKeys::M, IE_Pressed, this, &AReedPlayer::Dismount);
        Input->BindKey(EKeys::N, IE_Pressed, this, &AReedPlayer::CallWyrm);
        Input->BindKey(EKeys::O, IE_Pressed, this, &AReedPlayer::ThrowOrGustSurge);
        Input->BindKey(EKeys::O, IE_Released, this, &AReedPlayer::ThrowReleased);
        Input->BindKey(EKeys::P, IE_Pressed, this, &AReedPlayer::KickOrGustSurge);
        Input->BindKey(EKeys::P, IE_Released, this, &AReedPlayer::KickReleased);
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
        Input->BindKey(EKeys::LeftMouseButton, IE_Released, this, &AReedPlayer::ThrowReleased);
        Input->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AReedPlayer::KickOrGustSurge);
        Input->BindKey(EKeys::RightMouseButton, IE_Released, this, &AReedPlayer::KickReleased);
        Input->BindAxisKey(EKeys::MouseX, this, &AReedPlayer::TurnRight);
        Input->BindAxisKey(EKeys::MouseY, this, &AReedPlayer::LookUp);
        Input->BindAxisKey(EKeys::MouseWheelAxis, this, &AReedPlayer::ZoomCamera);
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

void AReedPlayer::ZoomCamera(float Value)
{
    if (bGameMenuOpen || Value == 0.f) return;
    CameraRig->AddZoom(Value);
}

void AReedPlayer::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (IsLocallyControlled())
    {
        CameraRig->Update(CameraArm, ViewCamera,
            {MountedWyrm != nullptr, bTailwind || DashQuirkTimer > 0.f, bSprinting && GetVelocity().Size2D() > 300.f},
            DeltaSeconds);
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
        const AReedJam* Jam = AReedJam::Get(GetWorld());
        const float MoraleScale = Jam ? Jam->VigorScale() : 1.f;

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
            Vigor = FMath::Clamp(Vigor + 0.45f * VigorRegenScale * MoraleScale * DeltaSeconds, 0.f, 3.f);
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
            Vigor = FMath::Clamp(Vigor + Regen * VigorRegenScale * MoraleScale * DeltaSeconds, 0.f, 3.f);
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
        UpdateOnFoot(DeltaSeconds);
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
        MoveOnFoot(Forward, Right);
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

void AReedPlayer::Interact() { if (!bGameMenuOpen) { ActionAnimKind = 3; ActionAnimTimer = 0.34f; if (IsHoldingItem()) FaceAim(); ServerPlay(EReedIntent::Interact); } }
void AReedPlayer::Retrieve() { if (!bGameMenuOpen) { ActionAnimKind = 3; ActionAnimTimer = 0.34f; ServerPlay(EReedIntent::Retrieve); } }
void AReedPlayer::ThrowBall() { if (!bGameMenuOpen) { ActionAnimKind = 1; ActionAnimTimer = 0.34f; FaceAim(); ServerPlay(EReedIntent::Throw); } }
void AReedPlayer::Kick() { if (!bGameMenuOpen) { ActionAnimKind = 2; ActionAnimTimer = 0.34f; FaceAim(); ServerPlay(EReedIntent::Kick); } }
void AReedPlayer::ToggleMat() { if (!bGameMenuOpen) { if (IsHoldingItem()) FaceAim(); ServerPlay(EReedIntent::Mat); } }
void AReedPlayer::ToggleMount() { if (!bGameMenuOpen) ServerPlay(EReedIntent::Mount); }
void AReedPlayer::Dismount() { if (!bGameMenuOpen) ServerPlay(EReedIntent::Dismount); }
void AReedPlayer::ReturnToClearing() { FaceAim(); ServerReturnToClearing(); }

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
    if (AReedInstrument* Instrument = GetHeldInstrument()) Instrument->DropIfHeldBy(this);
    if (UCharacterMovementComponent* Move = GetCharacterMovement())
    {
        Move->StopMovementImmediately();
        Move->SetMovementMode(MOVE_Walking);
    }
    const double Side = Slot == 2 ? 1.0 : -1.0;
    const FVector SpawnLoc(Side * 132.0, Side * 120.0, 100.0);
    const FRotator SpawnRot(0.0, Slot == 2 ? 180.0 : 0.0, 0.0);
    SetActorLocationAndRotation(SpawnLoc, SpawnRot, false, nullptr, ETeleportType::TeleportPhysics);
    if (AController* Owning = GetController()) Owning->ClientSetRotation(SpawnRot);
    ForceNetUpdate();
}

void AReedPlayer::KickOrGustSurge()
{
    if (bGameMenuOpen) return;
    if (MountedWyrm)
    {
        GustSurge();
    }
    else if (GetHeldInstrument())
    {
        PressNote(true);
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
    else if (GetHeldInstrument())
    {
        PressNote(false);
    }
    else
    {
        ThrowBall();
    }
}

AReedInstrument* AReedPlayer::GetHeldInstrument() const
{
    return AReedInstrument::HeldBy(this);
}

void AReedPlayer::PressNote(bool bHigh)
{
    if (AReedInstrument* Instrument = GetHeldInstrument()) Instrument->Press(bHigh, GetControlRotation().Pitch);
}

void AReedPlayer::ReleaseNote(bool bHigh)
{
    if (AReedInstrument* Instrument = GetHeldInstrument()) Instrument->Release(bHigh);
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
    HornCall->SetVolumeMultiplier(HornVolume * UReedSettings::Volume(EReedSound::Effects));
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
    if (GetController()) SetActorRotation(FRotator(0.f, GetControlRotation().Yaw, 0.f));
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
        if (Item->IsA<AReedBall>() || Item->IsA<AReedMat>() || Item->IsA<AReedInstrument>()) return;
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

    AReedInstrument* HeldInstrument = GetHeldInstrument();

    if (Intent == EReedIntent::CallWyrm)
    {
        if (MountedWyrm || HeldMat || HeldInstrument || (Ball && Ball->GetHolder() == this) || Now < NextCallAt) return;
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
        if (HeldInstrument)
        {
            if (HeldInstrument->TryPlace(this)) NextPlayAt = Now + .25;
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
        AReedInstrument* Instrument = AReedInstrument::FindLoose(this, BestMatDist);
        if (Instrument && Instrument->TryPickUp(this))
        {
            NextPlayAt = Now + .25;
            return;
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
        if ((Ball && Ball->GetHolder() == this) || HeldMat != nullptr || HeldInstrument)
        {
            return;
        }
        MountNearestWyrm();
        return;
    }

    if (MountedWyrm || HeldInstrument || !Ball) return;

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

