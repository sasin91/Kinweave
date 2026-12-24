#include "ReedGameMode.h"

#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericApplication.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "GameMapsSettings.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ReedBall.h"
#include "ReedBridge.h"
#include "ReedClearing.h"
#include "ReedControlsOverlay.h"
#include "ReedCreature.h"
#include "ReedForage.h"
#include "ReedGuestWindow.h"
#include "ReedMat.h"
#include "ReedPlayer.h"
#include "ReedWyrm.h"
#include "Widgets/SWindow.h"

DEFINE_LOG_CATEGORY_STATIC(LogReedwake, Log, All);

namespace
{
bool IsPlayerTwoKey(const FKey& Key)
{
    return Key == EKeys::I || Key == EKeys::J || Key == EKeys::K || Key == EKeys::L ||
           Key == EKeys::U || Key == EKeys::O || Key == EKeys::P || Key == EKeys::M ||
           Key == EKeys::RightControl || Key == EKeys::RightShift ||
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
    Mats[0] = GetWorld()->SpawnActor<AReedMat>(FVector(620, -240, 0), FRotator::ZeroRotator);
    Mats[1] = GetWorld()->SpawnActor<AReedMat>(FVector(620, 240, 0), FRotator::ZeroRotator);
    Forages[0] = GetWorld()->SpawnActor<AReedForage>(FVector(1580, -420, 0), FRotator::ZeroRotator);
    Forages[1] = GetWorld()->SpawnActor<AReedForage>(FVector(1760, 380, 0), FRotator::ZeroRotator);
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const double Side = Index == 0 ? -1. : 1.;
        Creatures[Index] = GetWorld()->SpawnActor<AReedCreature>(
            FVector(Side * 103, Side * 255, 0), FRotator::ZeroRotator);
        Creatures[Index]->Initialize(Index + 1);
    }
    Wyrms[0] = GetWorld()->SpawnActor<AReedWyrm>(FVector(-220, -1100, 0), FRotator(0, -90, 0));
    if (Wyrms[0]) Wyrms[0]->Initialize(1);
    Wyrms[1] = GetWorld()->SpawnActor<AReedWyrm>(FVector(220, -1100, 0), FRotator(0, -90, 0));
    if (Wyrms[1]) Wyrms[1]->Initialize(2);
    Super::StartPlay();
    const bool bDualWindow = FParse::Param(FCommandLine::Get(), TEXT("KinweaveDualWindow"));
    const bool bSplitScreen = FParse::Param(FCommandLine::Get(), TEXT("KinweaveSplitScreen"));
    const bool bUseDual = bDualWindow && !bSplitScreen;
    bSplitScreenMode = bSplitScreen;
    if ((bDualWindow || bSplitScreen) && GetWorld()->GetNetMode() != NM_DedicatedServer)
    {
        UGameMapsSettings* Settings = GetMutableDefault<UGameMapsSettings>();
        Settings->SetSkipAssigningGamepadToPlayer1(
            FParse::Param(FCommandLine::Get(), TEXT("KinweaveGamepadP2")));
        if (bUseDual)
        {
            Settings->bUseSplitscreen = false;
        }
        else
        {
            Settings->bUseSplitscreen = true;
            Settings->TwoPlayerSplitscreenLayout =
                FParse::Param(FCommandLine::Get(), TEXT("KinweaveSplitHorizontal"))
                    ? ETwoPlayerSplitScreenType::Horizontal
                    : ETwoPlayerSplitScreenType::Vertical;
        }

        if (UGameInstance* GI = GetGameInstance(); GI && GI->GetNumLocalPlayers() < 2)
        {
            UGameplayStatics::CreatePlayer(GetWorld(), 1, true);
        }
        if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
        {
            if (bUseDual)
            {
                Viewport->SetForceDisableSplitscreen(true);
                if (TSharedPtr<SWindow> MainWindow = Viewport->GetWindow(); MainWindow.IsValid())
                {
                    MainWindow->SetTitle(FText::FromString(TEXT("Kinweave \u2014 Pip (Player 1)")));
                }
                if (UGameInstance* GI = GetGameInstance(); GI && GI->GetNumLocalPlayers() >= 2)
                {
                    if (ULocalPlayer* Second = GI->GetLocalPlayerByIndex(1); Second && Second->PlayerController)
                    {
                        if (AReedPlayer* GuestPlayer = Cast<AReedPlayer>(Second->PlayerController->GetPawn()))
                        {
                            GuestWindow = NewObject<UReedGuestWindow>(this);
                            GuestWindow->Open(GetWorld(), GuestPlayer);
                        }
                    }
                }
            }
            else
            {
                Viewport->UpdateActiveSplitscreenType();
            }
        }
    }
    if (GetWorld()->GetNetMode() != NM_DedicatedServer &&
        FSlateApplication::IsInitialized() && FApp::CanEverRender())
    {
        if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
        {
            Viewport->SetMouseCaptureMode(EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown);
            Viewport->SetMouseLockMode(EMouseLockMode::LockOnCapture);
            Viewport->SetHideCursorDuringCapture(true);
            if (APlayerController* FirstPC = GetWorld()->GetFirstPlayerController())
            {
                FirstPC->SetShowMouseCursor(false);
                FirstPC->SetInputMode(FInputModeGameOnly());
            }
            Viewport->OnOverrideInputKey().BindUObject(this, &AReedGameMode::RouteSplitScreenKey);
            if (UGameInstance* GI = GetGameInstance())
            {
                if (GI->GetNumLocalPlayers() >= 1)
                {
                    if (ULocalPlayer* First = GI->GetLocalPlayerByIndex(0))
                    {
                        TSharedRef<SReedControlsOverlay> Overlay1 = SNew(SReedControlsOverlay).PlayerSlot(1);
                        Viewport->AddViewportWidgetForPlayer(First, Overlay1, 10);
                        SlotOverlays[0] = Overlay1;
                    }
                }
                if (bSplitScreen && GI->GetNumLocalPlayers() >= 2)
                {
                    if (ULocalPlayer* Second = GI->GetLocalPlayerByIndex(1))
                    {
                        TSharedRef<SReedControlsOverlay> Overlay2 =
                            SNew(SReedControlsOverlay).PlayerSlot(2).bUseSplitScreenKeys(true);
                        Viewport->AddViewportWidgetForPlayer(Second, Overlay2, 10);
                        SlotOverlays[1] = Overlay2;
                    }
                }
            }
        }
    }
    SyncCreatureMemories();
    UE_LOG(LogReedwake, Display, TEXT("Reedwake started"));
}

void AReedGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (GuestWindow)
    {
        GuestWindow->Close();
        GuestWindow = nullptr;
    }
    if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
    {
        for (TSharedPtr<SReedControlsOverlay>& Widget : SlotOverlays)
        {
            if (Widget.IsValid())
            {
                Viewport->RemoveViewportWidgetForPlayer(nullptr, Widget.ToSharedRef());
                Widget.Reset();
            }
        }
        Viewport->OnOverrideInputKey().Unbind();
    }
    Super::EndPlay(EndPlayReason);
}

void AReedGameMode::ToggleControlsOverlay()
{
    bOverlayVisible = !bOverlayVisible;
    for (const TSharedPtr<SReedControlsOverlay>& Widget : SlotOverlays)
    {
        if (Widget.IsValid())
        {
            Widget->SetChromeVisible(bOverlayVisible);
        }
    }
    if (GuestWindow)
    {
        GuestWindow->SetOverlayVisible(bOverlayVisible);
    }
}

void AReedGameMode::ToggleCharacterPane(int32 Slot)
{
    if (Slot < 1 || Slot > 2) return;
    bCharacterPaneVisible[Slot - 1] = !bCharacterPaneVisible[Slot - 1];
    const bool bVisible = bCharacterPaneVisible[Slot - 1];
    if (TSharedPtr<SReedControlsOverlay>& Overlay = SlotOverlays[Slot - 1]; Overlay.IsValid())
    {
        Overlay->SetCharacterPaneVisible(bVisible);
    }
    else if (Slot == 2 && GuestWindow)
    {
        GuestWindow->SetCharacterPaneVisible(bVisible);
    }
}

void AReedGameMode::UpdateHud(int32 Slot, const FReedHudState& State)
{
    if (Slot < 1 || Slot > 2) return;
    if (TSharedPtr<SReedControlsOverlay>& Overlay = SlotOverlays[Slot - 1]; Overlay.IsValid())
    {
        Overlay->UpdateHud(State);
    }
    else if (Slot == 2 && GuestWindow)
    {
        GuestWindow->UpdateHud(State);
    }
}

void AReedGameMode::UpdateFlightOverlay(int32 Slot, bool bMounted, float Vigor, bool bTailwind)
{
    if (Slot < 1 || Slot > 2) return;
    if (TSharedPtr<SReedControlsOverlay>& Overlay = SlotOverlays[Slot - 1]; Overlay.IsValid())
    {
        Overlay->SetFlightStatus(bMounted, Vigor, bTailwind, Slot == 2 && bSplitScreenMode);
    }
    else if (Slot == 2 && GuestWindow)
    {
        GuestWindow->SetFlightStatus(bMounted, Vigor, bTailwind);
    }
}

void AReedGameMode::SyncCreatureMemories()
{
    if (!Bridge) return;
    for (int32 Index = 0; Index < 2; ++Index)
    {
        if (Creatures[Index])
        {
            Creatures[Index]->SetCurrentSense(Bridge->HasSensedCurrent(Index + 1));
        }
    }
}

bool AReedGameMode::RouteSplitScreenKey(FInputKeyEventArgs& EventArgs)
{
    if (EventArgs.Key == EKeys::Escape && EventArgs.Event == IE_Pressed)
    {
        if (FSlateApplication::IsInitialized())
        {
            FSlateApplication& Slate = FSlateApplication::Get();
            Slate.ReleaseAllPointerCapture();
            if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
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
        if (APlayerController* FirstPC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
        {
            FirstPC->SetShowMouseCursor(true);
            FirstPC->FlushPressedKeys();
        }
        return true;
    }
    if (EventArgs.Key == EKeys::F1 && EventArgs.Event == IE_Pressed)
    {
        ToggleControlsOverlay();
        return true;
    }
    if (EventArgs.Key == EKeys::Tab && EventArgs.Event == IE_Pressed)
    {
        ToggleCharacterPane(1);
        return true;
    }
    if (bSplitScreenMode && EventArgs.Key == EKeys::BackSpace && EventArgs.Event == IE_Pressed)
    {
        ToggleCharacterPane(2);
        return true;
    }
    if (bSplitScreenMode && IsPlayerTwoKey(EventArgs.Key))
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
    if (APawn* Pawn = Player ? Player->GetPawn() : nullptr)
    {
        if (Ball) Ball->DropIfHeldBy(Pawn);
        for (AReedMat* Mat : Mats)
        {
            if (Mat) Mat->DropIfHeldBy(Pawn);
        }
        for (AReedWyrm* Wyrm : Wyrms)
        {
            if (Wyrm) Wyrm->Dismount(Pawn);
        }
    }
    if (Player == Seats[1].Get() && GuestWindow)
    {
        bCharacterPaneVisible[1] = false;
        GuestWindow->Close();
        GuestWindow = nullptr;
    }
    for (auto& Seat : Seats)
    {
        if (Seat.Get() == Player) Seat.Reset();
    }
    Super::Logout(Player);
}

void AReedGameMode::OnPlay(int32 Slot, const FString& Action, AReedBall* PlayedBall)
{
    if (PlayedBall != Ball || Slot < 1 || Slot > 2 || !Creatures[Slot - 1]) return;
    APawn* ActingPawn = Seats[Slot - 1].IsValid() ? Seats[Slot - 1]->GetPawn() : nullptr;
    const bool bInShallows =
        (ActingPawn && AReedClearing::SurfaceAt(GetWorld(), ActingPawn->GetActorLocation()) == EReedSurface::Shallows) ||
        AReedClearing::SurfaceAt(GetWorld(), PlayedBall->GetActorLocation()) == EReedSurface::Shallows;
    const FString Response = Creatures[Slot - 1]->React(
        Action, Ball, Bridge->HasInspected(), ActingPawn, bInShallows, Bridge->HasSensedCurrent(Slot));
    UE_LOG(LogReedwake, Display, TEXT("p%d %s -> %s"), Slot, *Action, *Response);
    Bridge->Observe(Slot, Action, Response);
    if (Response == TEXT("sense_current"))
    {
        Creatures[Slot - 1]->SetCurrentSense(true);
        SyncCreatureMemories();
    }
}
