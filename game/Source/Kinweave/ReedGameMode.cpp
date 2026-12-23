#include "ReedGameMode.h"

#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "GameMapsSettings.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ReedBall.h"
#include "ReedBridge.h"
#include "ReedClearing.h"
#include "ReedCreature.h"
#include "ReedPlayer.h"

DEFINE_LOG_CATEGORY_STATIC(LogReedwake, Log, All);

namespace
{
bool IsPlayerTwoKey(const FKey& Key)
{
    return Key == EKeys::I || Key == EKeys::J || Key == EKeys::K || Key == EKeys::L ||
           Key == EKeys::U || Key == EKeys::O || Key == EKeys::P ||
           Key == EKeys::Up || Key == EKeys::Down || Key == EKeys::Left || Key == EKeys::Right;
}
}

AReedGameMode::AReedGameMode()
{
    DefaultPawnClass = AReedPlayer::StaticClass();
    Bridge = CreateDefaultSubobject<UReedBridge>(TEXT("WorldBridge"));
}

void AReedGameMode::InitGame(const FString& Map, const FString& Options, FString& Error)
{
    Super::InitGame(Map, Options, Error);
    GetWorld()->SpawnActor<AReedClearing>();
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const double Side = Index == 0 ? -1. : 1.;
        Starts[Index] = GetWorld()->SpawnActor<APlayerStart>(
            FVector(Side * 132, Side * 120, 100), FRotator(0, Index * 180., 0));
    }
}

void AReedGameMode::StartPlay()
{
    Ball = GetWorld()->SpawnActor<AReedBall>(FVector(0, 0, 35), FRotator::ZeroRotator);
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const double Side = Index == 0 ? -1. : 1.;
        Creatures[Index] = GetWorld()->SpawnActor<AReedCreature>(
            FVector(Side * 103, Side * 255, 0), FRotator::ZeroRotator);
        Creatures[Index]->Initialize(Index + 1);
    }
    Super::StartPlay();
    if (FParse::Param(FCommandLine::Get(), TEXT("KinweaveSplitScreen")) &&
        GetWorld()->GetNetMode() != NM_DedicatedServer)
    {
        UGameMapsSettings* Settings = GetMutableDefault<UGameMapsSettings>();
        Settings->bUseSplitscreen = true;
        Settings->TwoPlayerSplitscreenLayout =
            FParse::Param(FCommandLine::Get(), TEXT("KinweaveSplitHorizontal"))
                ? ETwoPlayerSplitScreenType::Horizontal
                : ETwoPlayerSplitScreenType::Vertical;
        Settings->SetSkipAssigningGamepadToPlayer1(
            FParse::Param(FCommandLine::Get(), TEXT("KinweaveGamepadP2")));

        if (UGameInstance* GI = GetGameInstance(); GI && GI->GetNumLocalPlayers() < 2)
        {
            UGameplayStatics::CreatePlayer(GetWorld(), 1, true);
        }
        if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
        {
            Viewport->UpdateActiveSplitscreenType();
            Viewport->OnOverrideInputKey().BindUObject(this, &AReedGameMode::RouteSplitScreenKey);
        }
    }
    UE_LOG(LogReedwake, Display, TEXT("Reedwake started"));
}

void AReedGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
    {
        Viewport->OnOverrideInputKey().Unbind();
    }
    Super::EndPlay(EndPlayReason);
}

bool AReedGameMode::RouteSplitScreenKey(FInputKeyEventArgs& EventArgs)
{
    if (IsPlayerTwoKey(EventArgs.Key))
    {
        if (UGameInstance* GI = GetGameInstance(); GI && GI->GetNumLocalPlayers() >= 2)
        {
            ULocalPlayer* Second = GI->GetLocalPlayerByIndex(1);
            if (Second && Second->PlayerController)
            {
                IPlatformInputDeviceMapper& Mapper = IPlatformInputDeviceMapper::Get();
                const FPlatformUserId User = Second->GetPlatformUserId();
                if (User.IsValid())
                {
                    FInputDeviceId Device = Mapper.GetPrimaryInputDeviceForUser(User);
                    if (!Device.IsValid())
                    {
                        Device = Mapper.AllocateNewInputDeviceId();
                        Mapper.Internal_MapInputDeviceToUser(Device, User, EInputDeviceConnectionState::Connected);
                    }
                    EventArgs.InputDevice = Device;
                    EventArgs.ControllerId = 1;
                }
            }
        }
    }
    return false;
}

FString AReedGameMode::InitNewPlayer(APlayerController* Player, const FUniqueNetIdRepl& Id,
    const FString& Options, const FString& Portal)
{
    for (auto& Seat : Seats)
    {
        if (Seat.IsValid()) continue;
        Seat = Player;
        const FString Error = Super::InitNewPlayer(Player, Id, Options, Portal);
        if (!Error.IsEmpty()) Seat.Reset();
        return Error;
    }
    return TEXT("Reedwake already has two players");
}

AActor* AReedGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
    return Starts[Seats[1].Get() == Player ? 1 : 0];
}

APawn* AReedGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* Player, const FTransform& Transform)
{
    APawn* Pawn = Super::SpawnDefaultPawnAtTransform_Implementation(Player, Transform);
    if (AReedPlayer* Partner = Cast<AReedPlayer>(Pawn))
    {
        const int32 Slot = Seats[1].Get() == Player ? 2 : 1;
        Partner->AssignSlot(Slot);
        UE_LOG(LogReedwake, Display, TEXT("Joined p%d at %s"), Slot, *Pawn->GetActorLocation().ToString());
    }
    return Pawn;
}

void AReedGameMode::Logout(AController* Player)
{
    if (Ball) Ball->DropIfHeldBy(Player->GetPawn());
    for (auto& Seat : Seats)
    {
        if (Seat.Get() == Player) Seat.Reset();
    }
    Super::Logout(Player);
}

void AReedGameMode::OnPlay(int32 Slot, const FString& Action, AReedBall* PlayedBall)
{
    if (PlayedBall != Ball || Slot < 1 || Slot > 2 || !Creatures[Slot - 1]) return;
    APawn* ActorPawn = Seats[Slot - 1].IsValid() ? Seats[Slot - 1]->GetPawn() : nullptr;
    const FString Response = Creatures[Slot - 1]->React(Action, Ball, Bridge->HasInspected(), ActorPawn);
    UE_LOG(LogReedwake, Display, TEXT("p%d %s -> %s"), Slot, *Action, *Response);
    Bridge->Observe(Slot, Action, Response);
}
