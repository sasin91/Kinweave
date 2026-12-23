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
}

void AReedPlayer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AReedPlayer, Slot);
    DOREPLIFETIME(AReedPlayer, MountedWyrm);
    DOREPLIFETIME(AReedPlayer, FlightSpeed);
    DOREPLIFETIME(AReedPlayer, Vigor);
    DOREPLIFETIME(AReedPlayer, bTailwind);
    DOREPLIFETIME(AReedPlayer, BankAngle);
    DOREPLIFETIME(AReedPlayer, WingbeatVisualTimer);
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
    bTailwind = false;
    BankAngle = 0.f;
    WingbeatVisualTimer = 0.f;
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

void AReedPlayer::UpdateFlightOverlay()
{
    const bool bMounted = (MountedWyrm != nullptr);
    const int32 VigorCharges = FMath::Clamp(FMath::FloorToInt(Vigor + 0.001f), 0, 3);
    const bool bChanged = !bHasFlightOverlayState ||
        bMounted != bLastOverlayMounted ||
        VigorCharges != LastOverlayVigor ||
        bTailwind != bLastOverlayTailwind;
    if (!bChanged) return;

    bHasFlightOverlayState = true;
    bLastOverlayMounted = bMounted;
    LastOverlayVigor = VigorCharges;
    bLastOverlayTailwind = bTailwind;

    if (ClientOverlay.IsValid())
    {
        ClientOverlay->SetFlightStatus(bMounted, Vigor, bTailwind, IsSplitScreenGuest());
    }
    if (AReedGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AReedGameMode>() : nullptr)
    {
        Mode->UpdateFlightOverlay(Slot, bMounted, Vigor, bTailwind);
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
        bHasFlightOverlayState = false;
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
    Input->BindKey(EKeys::Gamepad_RightShoulder, IE_Pressed, this, &AReedPlayer::ThrowOrGustSurge);
    Input->BindKey(EKeys::Gamepad_RightTrigger, IE_Pressed, this, &AReedPlayer::ThrowOrGustSurge);
    Input->BindKey(EKeys::Gamepad_FaceButton_Right, IE_Pressed, this, &AReedPlayer::KickOrGustSurge);
    Input->BindKey(EKeys::Gamepad_LeftShoulder, IE_Pressed, this, &AReedPlayer::KickOrGustSurge);
    Input->BindKey(EKeys::Gamepad_FaceButton_Left, IE_Pressed, this, &AReedPlayer::ToggleMat);
    Input->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Pressed, this, &AReedPlayer::JumpOrWingbeatPressed);
    Input->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Released, this, &AReedPlayer::JumpOrWingbeatReleased);
    Input->BindKey(EKeys::Gamepad_DPad_Up, IE_Pressed, this, &AReedPlayer::ToggleMount);
    if (IsSplitScreenGuest())
    {
        Input->BindKey(EKeys::U, IE_Pressed, this, &AReedPlayer::Retrieve);
        Input->BindKey(EKeys::O, IE_Pressed, this, &AReedPlayer::ThrowOrGustSurge);
        Input->BindKey(EKeys::P, IE_Pressed, this, &AReedPlayer::KickOrGustSurge);
        Input->BindKey(EKeys::H, IE_Pressed, this, &AReedPlayer::ToggleMat);
        Input->BindKey(EKeys::N, IE_Pressed, this, &AReedPlayer::ToggleMount);
        Input->BindKey(EKeys::RightShift, IE_Pressed, this, &AReedPlayer::JumpOrWingbeatPressed);
        Input->BindKey(EKeys::RightShift, IE_Released, this, &AReedPlayer::JumpOrWingbeatReleased);
        Input->BindKey(EKeys::RightControl, IE_Pressed, this, &AReedPlayer::GustSurge);
    }
    else
    {
        Input->BindKey(EKeys::E, IE_Pressed, this, &AReedPlayer::Retrieve);
        Input->BindKey(EKeys::F, IE_Pressed, this, &AReedPlayer::ToggleMat);
        Input->BindKey(EKeys::G, IE_Pressed, this, &AReedPlayer::ToggleMount);
        Input->BindKey(EKeys::LeftShift, IE_Pressed, this, &AReedPlayer::GustSurge);
        Input->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AReedPlayer::JumpOrWingbeatPressed);
        Input->BindKey(EKeys::SpaceBar, IE_Released, this, &AReedPlayer::JumpOrWingbeatReleased);
        Input->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AReedPlayer::ThrowOrGustSurge);
        Input->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AReedPlayer::KickOrGustSurge);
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
    if (CameraArm)
    {
        const float TargetArmLen = MountedWyrm ? 640.f : 395.f;
        CameraArm->TargetArmLength = FMath::FInterpTo(CameraArm->TargetArmLength, TargetArmLen, DeltaSeconds, 5.f);
    }

    bool bNearGroundWhileMounted = false;
    if (MountedWyrm && (HasAuthority() || IsLocallyControlled()))
    {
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

        if (FlightSpeed < 200.f && bNearGroundWhileMounted)
        {
            if (Move)
            {
                Move->MaxFlySpeed = 480.f;
                Move->MaxAcceleration = 1500.f;
                Move->BrakingDecelerationFlying = 1024.f;
            }
            Vigor = FMath::Clamp(Vigor + 0.45f * DeltaSeconds, 0.f, 3.f);
            bTailwind = false;
            BankAngle = FMath::FInterpTo(BankAngle, 0.f, DeltaSeconds, 6.f);
            const float NewYaw = FMath::FixedTurn(GetActorRotation().Yaw, AimRot.Yaw, 200.f * DeltaSeconds);
            SetActorRotation(FRotator(0.f, NewYaw, 0.f));
        }
        else
        {
            const float PitchRad = FMath::DegreesToRadians(FRotator::NormalizeAxis(AimRot.Pitch));
            FlightSpeed += (-FMath::Sin(PitchRad) * (PitchRad < 0.f ? 1450.f : 1100.f)) * DeltaSeconds;
            FlightSpeed = FMath::FInterpTo(FlightSpeed, 780.f, DeltaSeconds, 0.14f);
            FlightSpeed = FMath::Clamp(FlightSpeed, 520.f, 2400.f);

            const FReedWind Wind = AReedClearing::WindAt(GetActorLocation());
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

            const FVector DesiredVel = MyFwd * FlightSpeed + Wind.LiftVelocity +
                (bDrafting ? MyFwd * 120.f : FVector::ZeroVector) +
                ((FlightSpeed < 580.f && !Wind.bInThermal && !Wind.bInRidgeLift)
                    ? FVector(0.0, 0.0, -140.0)
                    : FVector::ZeroVector);

            if (Move)
            {
                Move->MaxFlySpeed = 2600.f;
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

            const float NewYaw = FMath::FixedTurn(GetActorRotation().Yaw, AimRot.Yaw, 200.f * DeltaSeconds);
            SetActorRotation(FRotator(0.f, NewYaw, 0.f));

            bTailwind = FlightSpeed >= 1350.f;
            const float Regen = (bTailwind ? 0.35f : 0.08f) +
                ((Wind.bInThermal || Wind.bInRidgeLift) ? 0.55f : 0.f) +
                (bDrafting ? 0.35f : 0.f);
            Vigor = FMath::Clamp(Vigor + Regen * DeltaSeconds, 0.f, 3.f);
            BankAngle = FMath::FInterpTo(BankAngle, FMath::Clamp(YawDeltaRate * -0.45f, -38.f, 38.f), DeltaSeconds, 8.f);

            if (bNearGroundWhileMounted && DesiredVel.Z < -50.f)
            {
                FlightSpeed = 0.f;
                bTailwind = false;
                if (Move) Move->Velocity = FVector::ZeroVector;
            }
        }

        WingbeatVisualTimer = FMath::Max(0.f, WingbeatVisualTimer - DeltaSeconds);
    }
    else if (HasAuthority() || IsLocallyControlled())
    {
        bHasLastAimYaw = false;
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

    UpdateFlightOverlay();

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

    const float Scale = GetDefault<UInputSettings>()->bEnableLegacyInputScales ? 2.5f : 1.0f;
    const bool bAirborneFlight = MountedWyrm != nullptr && !bNearGroundWhileMounted && FlightSpeed >= 200.f;
    if (bAirborneFlight)
    {
        if (Right != 0.f) AddControllerYawInput(Right * (75.f / Scale) * DeltaSeconds);
    }
    else
    {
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
    if (YawInput != 0.f) AddControllerYawInput(YawInput * (130.f / Scale) * DeltaSeconds);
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

void AReedPlayer::Retrieve() { ServerPlay(EReedIntent::Retrieve); }
void AReedPlayer::ThrowBall() { ServerPlay(EReedIntent::Throw); }
void AReedPlayer::Kick() { ServerPlay(EReedIntent::Kick); }
void AReedPlayer::ToggleMat() { ServerPlay(EReedIntent::Mat); }
void AReedPlayer::ToggleMount() { ServerPlay(EReedIntent::Mount); }

void AReedPlayer::JumpOrWingbeatPressed()
{
    if (MountedWyrm)
    {
        Wingbeat();
    }
    else
    {
        Jump();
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
    if (!MountedWyrm) return;
    if (GetNetMode() == NM_Client && IsLocallyControlled())
    {
        ApplyFlightAction(EReedFlightAction::Wingbeat);
    }
    ServerFlightAction(EReedFlightAction::Wingbeat);
}

void AReedPlayer::GustSurge()
{
    if (!MountedWyrm) return;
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
        FlightSpeed = FMath::Clamp(FMath::Max(FlightSpeed, 1050.f) + 650.f, 1550.f, 2400.f);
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
            FlightSpeed = 0.f;
            Vigor = FMath::Max(Vigor, 2.f);
            bTailwind = false;
            BankAngle = 0.f;
            WingbeatVisualTimer = 0.f;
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
                    ToggleMount();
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
                SmokePhase = ESmokePhase::WindDismount;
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
        case ESmokePhase::WindDismount:
            bHasSmokeMovePoint = false;
            if (MountedWyrm)
            {
                if (WindActionCooldown <= 0)
                {
                    ToggleMount();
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
