#include "ReedPlayer.h"

#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/InputSettings.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "Net/UnrealNetwork.h"
#include "ReedBall.h"
#include "ReedCreature.h"
#include "TimerManager.h"
#include "ReedGameMode.h"
#include "ReedShapes.h"

AReedPlayer::AReedPlayer()
{
    bReplicates = true;
    bUseControllerRotationYaw = true;
    PrimaryActorTick.bCanEverTick = true;
    GetCharacterMovement()->MaxWalkSpeed = 460.f;
    GetCharacterMovement()->bEnablePhysicsInteraction = false;

    auto* Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm"));
    Arm->SetupAttachment(GetRootComponent());
    Arm->TargetArmLength = 395.f;
    Arm->TargetOffset = FVector(0, 0, 185);
    Arm->SocketOffset = FVector(0, 120, 0);
    Arm->bUsePawnControlRotation = true;
    auto* Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("View"));
    Camera->SetupAttachment(Arm, USpringArmComponent::SocketName);
    Camera->SetRelativeRotation(FRotator(-20, 0, 0));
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
        }
    }
    Super::UnPossessed();
}

void AReedPlayer::BeginPlay()
{
    Super::BeginPlay();
#if WITH_EDITOR
    if (GetNetMode() == NM_Client && FParse::Value(FCommandLine::Get(), TEXT("ReedTest="), Scenario))
    {
        FTimerHandle Timer;
        GetWorldTimerManager().SetTimer(Timer, this, &AReedPlayer::SmokeStep, .1f, true);
    }
#endif
    if (GetNetMode() == NM_DedicatedServer) return;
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

void AReedPlayer::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindKey(EKeys::E, IE_Pressed, this, &AReedPlayer::Retrieve);
    Input->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AReedPlayer::ThrowBall);
    Input->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AReedPlayer::Kick);
    Input->BindAxisKey(EKeys::MouseX, this, &AReedPlayer::AddControllerYawInput);
    Input->BindAxisKey(EKeys::MouseY, this, &AReedPlayer::LookUp);
}

void AReedPlayer::LookUp(float Value)
{
    AddControllerPitchInput(GetDefault<UInputSettings>()->bEnableLegacyInputScales ? -Value : Value);
}

void AReedPlayer::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const APlayerController* PC = GetController<APlayerController>();
    if (!PC || !PC->IsLocalController()) return;
    AddMovementInput(GetActorForwardVector(), PC->IsInputKeyDown(EKeys::W) - PC->IsInputKeyDown(EKeys::S));
    AddMovementInput(GetActorRightVector(), PC->IsInputKeyDown(EKeys::D) - PC->IsInputKeyDown(EKeys::A));
}

void AReedPlayer::Retrieve() { ServerPlay(EReedIntent::Retrieve); }
void AReedPlayer::ThrowBall() { ServerPlay(EReedIntent::Throw); }
void AReedPlayer::Kick() { ServerPlay(EReedIntent::Kick); }

void AReedPlayer::ServerPlay_Implementation(EReedIntent Intent)
{
    const double Now = GetWorld()->GetTimeSeconds();
    AReedGameMode* Mode = GetWorld()->GetAuthGameMode<AReedGameMode>();
    if (!Mode || !Slot || Now < NextPlayAt) return;

    TActorIterator<AReedBall> Balls(GetWorld());
    if (!Balls) return;
    AReedBall* Ball = *Balls;
    const TCHAR* Action = nullptr;
    switch (Intent)
    {
    case EReedIntent::Retrieve:
        if (Ball->TryRetrieve(this)) Action = TEXT("retrieve");
        break;
    case EReedIntent::Throw:
        if (Ball->TryThrow(this)) Action = TEXT("throw");
        break;
    case EReedIntent::Kick:
        if (Ball->TryKick(this)) Action = TEXT("kick");
        break;
    }
    if (Action)
    {
        NextPlayAt = Now + .25;
        Mode->OnPlay(Slot, Action, Ball);
    }
}

#if WITH_EDITOR
// Only the opt-in network smoke client drives these same public input actions.
void AReedPlayer::SmokeStep()
{
    if (!IsLocallyControlled() || Slot == 0) return;
    TActorIterator<AReedBall> Balls(GetWorld());
    if (!Balls) return;
    AReedBall* Ball = *Balls;
    AReedPlayer* Holder = Cast<AReedPlayer>(Ball->GetHolder());
    const int32 Current = Holder ? Holder->Slot : 0;
    if (Current != LastHolder)
    {
        UE_LOG(LogTemp, Display, TEXT("ReedTest holder=%d"), Current);
        LastHolder = Current;
    }
    if (!bSawFlight && !Current && Ball->GetActorLocation().Size2D() > 320.)
    {
        UE_LOG(LogTemp, Display, TEXT("ReedTest ball moved"));
        bSawFlight = true;
    }
    for (TActorIterator<AReedCreature> It(GetWorld()); It; ++It)
    {
        if (It->Slot < 1 || It->Slot > 2 || LastResponse[It->Slot - 1] == It->Reaction) continue;
        LastResponse[It->Slot - 1] = It->Reaction;
        UE_LOG(LogTemp, Display, TEXT("ReedTest p%d %s"), It->Slot, *It->Reaction);
    }
    if (Scenario == TEXT("throw"))
    {
        int32 Players = 0;
        for (TActorIterator<AReedPlayer> It(GetWorld()); It; ++It) ++Players;
        if (Players < 2) return;
    }
    if (++Samples == 8)
    {
        if (Scenario == TEXT("capture")) GetController<APlayerController>()->ConsoleCommand(TEXT("HighResShot 1"));
        if (Scenario == TEXT("kick")) Kick();
        if (Scenario == TEXT("hold") || Scenario == TEXT("throw")) Retrieve();
    }
    if (Scenario == TEXT("throw") && Samples == 20) ThrowBall();
}
#endif
