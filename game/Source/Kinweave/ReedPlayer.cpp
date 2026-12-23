#include "ReedPlayer.h"

#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/InputSettings.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Net/UnrealNetwork.h"
#include "ReedBall.h"
#include "ReedClearing.h"
#include "ReedControlsOverlay.h"
#include "ReedCreature.h"
#include "ReedForage.h"
#include "ReedMat.h"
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

    auto* Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm"));
    Arm->SetupAttachment(GetRootComponent());
    Arm->TargetArmLength = 395.f;
    Arm->TargetOffset = FVector(0, 0, 185);
    Arm->SocketOffset = FVector(0, 120, 0);
    Arm->bUsePawnControlRotation = true;
    ViewCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("View"));
    ViewCamera->SetupAttachment(Arm, USpringArmComponent::SocketName);
    ViewCamera->SetRelativeRotation(FRotator(-20, 0, 0));
}

void AReedPlayer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AReedPlayer, Slot);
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
        ClientOverlay = SNew(SReedControlsOverlay).PlayerSlot(Slot == 2 ? 2 : 1);
        ClientOverlay->SetVisibility(bClientOverlayVisible ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
        Viewport->AddViewportWidgetForPlayer(LP, ClientOverlay.ToSharedRef(), 10);
    }
}

void AReedPlayer::ToggleControlsOverlay()
{
    if (GetNetMode() != NM_Client || !IsLocallyControlled()) return;
    bClientOverlayVisible = !bClientOverlayVisible;
    if (ClientOverlay.IsValid())
    {
        ClientOverlay->SetVisibility(bClientOverlayVisible ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
    }
}

void AReedPlayer::UnPossessed()
{
    // The controller may already have released its pawn by GameMode::Logout.
    if (HasAuthority())
    {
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
    auto Oval = [this](FVector At, FVector Size, FLinearColor Tint)
    {
        return ReedShapes::Part(this, GetRootComponent(), TEXT("Sphere"), At, Size / 100., Tint);
    };
    const FLinearColor Bark(.14f,.065f,.045f);
    const FLinearColor Flax(.96f,.71f,.34f);
    Tunic = Oval({0,0,6}, {51,64,92}, Flax);
    OnRep_Slot();
    Oval({0,0,55}, {47,46,49}, Bark);
    Oval({0,0,38}, {56,64,19}, Flax);
    Oval({-3,0,69}, {72,77,11}, Flax);
    Oval({-3,0,75}, {48,51,23}, Flax);
    for (double Side : {-1., 1.})
    {
        Oval({21,Side*9,56}, {6,6,9}, Flax);
        Oval({7,Side*31,7}, {21,19,51}, Bark);
        Oval({0,Side*14,-51}, {21,22,66}, Bark);
        Oval({6,Side*14,-78}, {36,24,18}, Bark);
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
    Input->BindKey(EKeys::Gamepad_FaceButton_Bottom, IE_Pressed, this, &AReedPlayer::Retrieve);
    Input->BindKey(EKeys::Gamepad_RightShoulder, IE_Pressed, this, &AReedPlayer::ThrowBall);
    Input->BindKey(EKeys::Gamepad_RightTrigger, IE_Pressed, this, &AReedPlayer::ThrowBall);
    Input->BindKey(EKeys::Gamepad_FaceButton_Right, IE_Pressed, this, &AReedPlayer::Kick);
    Input->BindKey(EKeys::Gamepad_LeftShoulder, IE_Pressed, this, &AReedPlayer::Kick);
    Input->BindKey(EKeys::Gamepad_FaceButton_Left, IE_Pressed, this, &AReedPlayer::ToggleMat);
    Input->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Pressed, this, &ACharacter::Jump);
    Input->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Released, this, &ACharacter::StopJumping);
    if (IsSplitScreenGuest())
    {
        Input->BindKey(EKeys::U, IE_Pressed, this, &AReedPlayer::Retrieve);
        Input->BindKey(EKeys::O, IE_Pressed, this, &AReedPlayer::ThrowBall);
        Input->BindKey(EKeys::P, IE_Pressed, this, &AReedPlayer::Kick);
        Input->BindKey(EKeys::H, IE_Pressed, this, &AReedPlayer::ToggleMat);
        Input->BindKey(EKeys::RightShift, IE_Pressed, this, &ACharacter::Jump);
        Input->BindKey(EKeys::RightShift, IE_Released, this, &ACharacter::StopJumping);
    }
    else
    {
        Input->BindKey(EKeys::E, IE_Pressed, this, &AReedPlayer::Retrieve);
        Input->BindKey(EKeys::F, IE_Pressed, this, &AReedPlayer::ToggleMat);
        Input->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ACharacter::Jump);
        Input->BindKey(EKeys::SpaceBar, IE_Released, this, &ACharacter::StopJumping);
        Input->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AReedPlayer::ThrowBall);
        Input->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AReedPlayer::Kick);
        Input->BindAxisKey(EKeys::MouseX, this, &AReedPlayer::AddControllerYawInput);
        Input->BindAxisKey(EKeys::MouseY, this, &AReedPlayer::LookUp);
        if (GetNetMode() == NM_Client)
        {
            Input->BindKey(EKeys::F1, IE_Pressed, this, &AReedPlayer::ToggleControlsOverlay);
        }
    }
}

void AReedPlayer::LookUp(float Value)
{
    AddControllerPitchInput(GetDefault<UInputSettings>()->bEnableLegacyInputScales ? -Value : Value);
}

void AReedPlayer::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (HasAuthority() || IsLocallyControlled())
    {
        if (UCharacterMovementComponent* Move = GetCharacterMovement())
        {
            switch (AReedClearing::SurfaceAt(GetWorld(), GetActorLocation()))
            {
            case EReedSurface::Clay:
                Move->MaxWalkSpeed = 480.f;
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
                    Move->MaxWalkSpeed = 450.f;
                    Move->GroundFriction = 7.f;
                    Move->BrakingDecelerationWalking = 1800.f;
                    Move->MaxAcceleration = 1800.f;
                }
                else
                {
                    Move->MaxWalkSpeed = 320.f;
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
                Move->MaxWalkSpeed = 460.f;
                Move->GroundFriction = 8.f;
                Move->BrakingDecelerationWalking = 2048.f;
                Move->MaxAcceleration = 2048.f;
                break;
            }
        }
    }
    APlayerController* PC = GetController<APlayerController>();
    if (!PC || !PC->IsLocalController()) return;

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
    if (Forward != 0.f) AddMovementInput(GetActorForwardVector(), Forward);
    if (Right != 0.f) AddMovementInput(GetActorRightVector(), Right);

    float YawInput = ApplyDeadzone(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX));
    float PitchInput = ApplyDeadzone(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY));
    if (bGuest)
    {
        YawInput += (PC->IsInputKeyDown(EKeys::Right) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::Left) ? 1.f : 0.f);
        PitchInput += (PC->IsInputKeyDown(EKeys::Up) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::Down) ? 1.f : 0.f);
    }
    YawInput = FMath::Clamp(YawInput, -1.f, 1.f);
    PitchInput = FMath::Clamp(PitchInput, -1.f, 1.f);
    const float Scale = GetDefault<UInputSettings>()->bEnableLegacyInputScales ? 2.5f : 1.0f;
    if (YawInput != 0.f) AddControllerYawInput(YawInput * (130.f / Scale) * DeltaSeconds);
    if (PitchInput != 0.f) LookUp(PitchInput * (85.f / Scale) * DeltaSeconds);

#if WITH_EDITOR
    if (bHasSmokeMovePoint)
    {
        const FVector ToTarget = SmokeMovePoint - GetActorLocation();
        if (ToTarget.Size2D() > 65.0)
        {
            const FVector Dir = FVector(ToTarget.X, ToTarget.Y, 0.0).GetSafeNormal();
            AddMovementInput(Dir, 1.f);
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

void AReedPlayer::Retrieve() { ServerPlay(EReedIntent::Retrieve); }
void AReedPlayer::ThrowBall() { ServerPlay(EReedIntent::Throw); }
void AReedPlayer::Kick() { ServerPlay(EReedIntent::Kick); }
void AReedPlayer::ToggleMat() { ServerPlay(EReedIntent::Mat); }

void AReedPlayer::ServerPlay_Implementation(EReedIntent Intent)
{
    const double Now = GetWorld()->GetTimeSeconds();
    AReedGameMode* Mode = GetWorld()->GetAuthGameMode<AReedGameMode>();
    if (!Mode || !Slot || Now < NextPlayAt) return;

    TActorIterator<AReedBall> Balls(GetWorld());
    if (!Balls) return;
    AReedBall* Ball = *Balls;

    AReedMat* HeldMat = nullptr;
    for (TActorIterator<AReedMat> It(GetWorld()); It; ++It)
    {
        if (It->GetHolder() == this)
        {
            HeldMat = *It;
            break;
        }
    }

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
            else
            {
                AReedForage* NearestForage = nullptr;
                double BestDist = 200.0;
                for (TActorIterator<AReedForage> It(GetWorld()); It; ++It)
                {
                    if (!It->bAvailable) continue;
                    const double Dist = FVector::Dist2D(GetActorLocation(), It->GetActorLocation());
                    if (Dist <= BestDist)
                    {
                        BestDist = Dist;
                        NearestForage = *It;
                    }
                }
                if (NearestForage && NearestForage->TryGather(this))
                {
                    NextPlayAt = Now + .25;
                    return;
                }
            }
        }
        break;
    case EReedIntent::Throw:
        if (Ball->TryThrow(this)) Action = TEXT("throw");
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
