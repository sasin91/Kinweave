#include "ReedGameMode.h"

#include "EngineUtils.h"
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
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ReedBall.h"
#include "ReedBasket.h"
#include "ReedBridge.h"
#include "ReedClearing.h"
#include "ReedControlsOverlay.h"
#include "ReedCreature.h"
#include "ReedForage.h"
#include "ReedGuestWindow.h"
#include "ReedInstrument.h"
#include "ReedJam.h"
#include "ReedMat.h"
#include "ReedPlayer.h"
#include "ReedSettings.h"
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
    Basket = GetWorld()->SpawnActor<AReedBasket>(FVector(360, 690, 0), FRotator::ZeroRotator);
    Bridge->BindBasket(Basket);
    Ball = GetWorld()->SpawnActor<AReedBall>(FVector(0, 0, 35), FRotator::ZeroRotator);
    Mats[0] = GetWorld()->SpawnActor<AReedMat>(FVector(620, -240, 0), FRotator::ZeroRotator);
    Mats[1] = GetWorld()->SpawnActor<AReedMat>(FVector(620, 240, 0), FRotator::ZeroRotator);
    Jam = GetWorld()->SpawnActor<AReedJam>(AReedJam::FireLocation, FRotator::ZeroRotator);
    // On the far side of the fire from the basket, beyond its weaving reach.
    Instruments[0] = GetWorld()->SpawnActor<AReedInstrument>(
        AReedJam::FireLocation + FVector(-108, -42, 5), FRotator(0, 20, 0));
    Instruments[0]->Initialize(EReedInstrumentKind::Drum);
    Instruments[1] = GetWorld()->SpawnActor<AReedInstrument>(
        AReedJam::FireLocation + FVector(-82, 74, 2.5), FRotator(0, -48, 0));
    Instruments[1]->Initialize(EReedInstrumentKind::Flute);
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
                            // Wait a tick so Slate finishes destroying the window first.
                            GuestWindow->OnClosedByPlayer.BindWeakLambda(this, [this]()
                            {
                                GetWorldTimerManager().SetTimerForNextTick(this, &AReedGameMode::RemoveGuest);
                            });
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
                        BindOverlayCallbacks(1, Overlay1);
                        Viewport->AddViewportWidgetForPlayer(First, Overlay1, 10);
                        SlotOverlays[0] = Overlay1;
                        RefreshMenuOptions(1);
                    }
                }
                if (bSplitScreen && GI->GetNumLocalPlayers() >= 2)
                {
                    if (ULocalPlayer* Second = GI->GetLocalPlayerByIndex(1))
                    {
                        TSharedRef<SReedControlsOverlay> Overlay2 =
                            SNew(SReedControlsOverlay).PlayerSlot(2).bUseSplitScreenKeys(true);
                        BindOverlayCallbacks(2, Overlay2);
                        Viewport->AddViewportWidgetForPlayer(Second, Overlay2, 10);
                        SlotOverlays[1] = Overlay2;
                        RefreshMenuOptions(2);
                    }
                }
                if (GuestWindow)
                {
                    FReedMenuCallbacks GuestCallbacks;
                    GuestCallbacks.OnResume = [this]() { SetGameMenuVisible(2, false); };
                    GuestCallbacks.OnOpenCharacterPane = [this]()
                    {
                        SetGameMenuVisible(2, false);
                        bCharacterPaneVisible[1] = true;
                        if (GuestWindow) GuestWindow->SetCharacterPaneVisible(true);
                    };
                    GuestCallbacks.OnToggleHudChrome = [this]()
                    {
                        ToggleControlsOverlay();
                        RefreshMenuOptions(1);
                        RefreshMenuOptions(2);
                    };
                    GuestCallbacks.OnMouseSensitivityChanged = [this](float Value)
                    {
                        if (AReedPlayer* P = GetPlayerForSlot(2)) P->SetMouseSensitivity(Value);
                    };
                    GuestCallbacks.OnInvertLookYChanged = [this](bool bInvert)
                    {
                        if (AReedPlayer* P = GetPlayerForSlot(2)) P->SetInvertLookY(bInvert);
                    };
                    GuestCallbacks.OnReturnToClearing = [this]()
                    {
                        SetGameMenuVisible(2, false);
                        if (AReedPlayer* P = GetPlayerForSlot(2)) P->ReturnToClearing();
                    };
                    GuestCallbacks.OnExitGame = [this]()
                    {
                        UKismetSystemLibrary::QuitGame(
                            GetWorld(), GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
                    };
                    GuestWindow->SetMenuCallbacks(GuestCallbacks);
                    RefreshMenuOptions(2);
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

AReedPlayer* AReedGameMode::GetPlayerForSlot(int32 Slot) const
{
    if (Slot < 1 || Slot > 2 || !Seats[Slot - 1].IsValid()) return nullptr;
    return Cast<AReedPlayer>(Seats[Slot - 1]->GetPawn());
}

AReedWyrm* AReedGameMode::GetCallPartner(const AReedPlayer* Player) const
{
    if (!IsValid(Player) || Player != GetPlayerForSlot(Player->Slot)) return nullptr;
    return Wyrms[Player->Slot - 1];
}

void AReedGameMode::RefreshMenuOptions(int32 Slot)
{
    if (Slot < 1 || Slot > 2) return;
    FReedMenuOptions Opts;
    if (const AReedPlayer* P = GetPlayerForSlot(Slot))
    {
        Opts.MouseSensitivity = P->GetMouseSensitivity();
        Opts.bInvertLookY = P->IsInvertLookY();
    }
    Opts.bShowHudChrome = bOverlayVisible;
    if (SlotOverlays[Slot - 1].IsValid())
    {
        SlotOverlays[Slot - 1]->SetMenuOptions(Opts);
    }
    else if (Slot == 2 && GuestWindow)
    {
        GuestWindow->SetMenuOptions(Opts);
    }
}

void AReedGameMode::BindOverlayCallbacks(int32 Slot, const TSharedRef<SReedControlsOverlay>& Overlay)
{
    FReedMenuCallbacks Callbacks;
    Callbacks.OnResume = [this, Slot]() { SetGameMenuVisible(Slot, false); };
    Callbacks.OnOpenCharacterPane = [this, Slot]()
    {
        SetGameMenuVisible(Slot, false);
        bCharacterPaneVisible[Slot - 1] = true;
        if (SlotOverlays[Slot - 1].IsValid())
        {
            SlotOverlays[Slot - 1]->SetCharacterPaneVisible(true);
        }
        else if (Slot == 2 && GuestWindow)
        {
            GuestWindow->SetCharacterPaneVisible(true);
        }
    };
    Callbacks.OnToggleHudChrome = [this]()
    {
        ToggleControlsOverlay();
        RefreshMenuOptions(1);
        RefreshMenuOptions(2);
    };
    Callbacks.OnMouseSensitivityChanged = [this, Slot](float Value)
    {
        if (AReedPlayer* P = GetPlayerForSlot(Slot)) P->SetMouseSensitivity(Value);
    };
    Callbacks.OnInvertLookYChanged = [this, Slot](bool bInvert)
    {
        if (AReedPlayer* P = GetPlayerForSlot(Slot)) P->SetInvertLookY(bInvert);
    };
    Callbacks.OnReturnToClearing = [this, Slot]()
    {
        SetGameMenuVisible(Slot, false);
        if (AReedPlayer* P = GetPlayerForSlot(Slot)) P->ReturnToClearing();
    };
    Callbacks.OnExitGame = [this]()
    {
        UKismetSystemLibrary::QuitGame(
            GetWorld(), GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
    };
    Overlay->SetMenuCallbacks(Callbacks);
}

bool AReedGameMode::IsGameMenuVisible(int32 Slot) const
{
    return (Slot == 1 || Slot == 2) ? bGameMenuVisible[Slot - 1] : false;
}

#if WITH_EDITOR
// Opens one options tab in both windows. "save" stores choices and the next run's "load" reads them back.
void AReedGameMode::CheckOptions(const FString& Page)
{
    UReedSettings* Settings = UReedSettings::Get();
    if (!Settings)
    {
        UE_LOG(LogTemp, Error, TEXT("ReedTest options missing"));
        return;
    }
    auto Report = [Settings](const TCHAR* Label)
    {
        auto Read = [](const TCHAR* Name) { return IConsoleManager::Get().FindConsoleVariable(Name)->GetInt(); };
        UE_LOG(LogTemp, Display, TEXT("ReedTest options %s preset=%d fog=%d lumen=%d reflections=%d scale=%d music=%.2f brightness=%.2f mode=%d size=%dx%d"),
            Label, Settings->GetPreset(), Read(TEXT("r.VolumetricFog")), Read(TEXT("r.Lumen.DiffuseIndirect.Allow")),
            Read(TEXT("r.Lumen.Reflections.Allow")), Settings->GetRenderScale(), Settings->MusicVolume, Settings->Brightness,
            static_cast<int32>(Settings->GetFullscreenMode()), Settings->GetScreenResolution().X, Settings->GetScreenResolution().Y);
    };
    Report(TEXT("start"));
    if (Page == TEXT("save"))
    {
        Settings->SetPreset(0);
        Settings->SetRenderScale(75);
        Settings->MusicVolume = 0.25f;
        Settings->Brightness = 0.5f;
        Settings->SetScreenResolution(FIntPoint(1024, 576));
        Settings->ApplyNonResolutionSettings();
        Settings->SaveSettings();
        Report(TEXT("low"));
    }
    const int32 Tab = Page == TEXT("sound") ? 1 : Page == TEXT("gameplay") ? 2 : 0;
    for (int32 Slot = 1; Slot <= 2; ++Slot)
    {
        SetGameMenuVisible(Slot, true);
        if (SlotOverlays[Slot - 1].IsValid()) SlotOverlays[Slot - 1]->ShowOptions(Tab);
        else if (Slot == 2 && GuestWindow) GuestWindow->ShowOptions(Tab);
    }
}
#endif

void AReedGameMode::HandleEscape(int32 Slot)
{
    if (Slot < 1 || Slot > 2) return;
    if (bCharacterPaneVisible[Slot - 1])
    {
        ToggleCharacterPane(Slot);
        return;
    }
    SetGameMenuVisible(Slot, !bGameMenuVisible[Slot - 1]);
}

void AReedGameMode::SetGameMenuVisible(int32 Slot, bool bVisible)
{
    if (Slot < 1 || Slot > 2) return;
    bGameMenuVisible[Slot - 1] = bVisible;
    if (AReedPlayer* P = GetPlayerForSlot(Slot))
    {
        P->SetGameMenuOpen(bVisible);
    }
    if (bVisible)
    {
        RefreshMenuOptions(Slot);
    }
    if (SlotOverlays[Slot - 1].IsValid())
    {
        SlotOverlays[Slot - 1]->SetGameMenuVisible(bVisible);
    }
    else if (Slot == 2 && GuestWindow)
    {
        GuestWindow->SetGameMenuVisible(bVisible);
    }

    if (Slot == 1)
    {
        UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
        APlayerController* FirstPC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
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
            if (FirstPC)
            {
                FirstPC->FlushPressedKeys();
                FirstPC->SetShowMouseCursor(true);
                FInputModeGameAndUI Mode;
                Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
                Mode.SetHideCursorDuringCapture(false);
                FirstPC->SetInputMode(Mode);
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
            if (FirstPC)
            {
                FirstPC->SetShowMouseCursor(false);
                FirstPC->SetInputMode(FInputModeGameOnly());
            }
        }
    }
}

bool AReedGameMode::RouteSplitScreenKey(FInputKeyEventArgs& EventArgs)
{
    if (EventArgs.Key == EKeys::Escape && EventArgs.Event == IE_Pressed)
    {
        HandleEscape(1);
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

void AReedGameMode::RemoveGuest()
{
    // Logout drops held items, dismounts and frees the seat. The pawn goes with its controller.
    if (APlayerController* Guest = Cast<APlayerController>(Seats[1].Get()); Guest && Guest->IsLocalController())
    {
        UGameplayStatics::RemovePlayer(Guest, true);
    }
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
        for (AReedInstrument* Instrument : Instruments)
        {
            if (Instrument) Instrument->DropIfHeldBy(Pawn);
        }
        for (AReedWyrm* Wyrm : Wyrms)
        {
            if (Wyrm) Wyrm->Dismount(Pawn);
        }
    }
    if (Player == Seats[1].Get() && GuestWindow)
    {
        bCharacterPaneVisible[1] = false;
        bGameMenuVisible[1] = false;
        GuestWindow->Close();
        GuestWindow = nullptr;
    }
    for (auto& Seat : Seats)
    {
        if (Seat.Get() == Player) Seat.Reset();
    }
    Super::Logout(Player);
#if WITH_EDITOR
    if (FParse::Param(FCommandLine::Get(), TEXT("ReedCheckLeave")))
    {
        FTimerHandle Timer;
        GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            int32 Bodies = 0;
            for (TActorIterator<AReedPlayer> It(GetWorld()); It; ++It) ++Bodies;
            const int32 Seated = Seats[0].IsValid() + Seats[1].IsValid();
            UE_LOG(LogTemp, Display, TEXT("ReedTest left bodies=%d seats=%d"), Bodies, Seated);
        }), .5f, false);
    }
#endif
}

bool AReedGameMode::TryGather(AReedPlayer* Player)
{
    if (!Player || Player != GetPlayerForSlot(Player->Slot)) return false;
    const bool bFirstReed = Basket && Basket->GetStage() == EReedBasketStage::Empty;
    // Leave the first bundle available if we can't submit its observation.
    if (bFirstReed && !Bridge->CanAdvanceBasket(Player->Slot)) return false;

    const double Reach = Player->IsMounted() ? 260.0 : 200.0;
    for (AReedForage* Forage : Forages)
    {
        if (Forage && FVector::Dist2D(Player->GetActorLocation(), Forage->GetActorLocation()) <= Reach
            && Forage->TryGather(Player))
        {
            if (bFirstReed) Bridge->AdvanceBasket(Player->Slot);
            return true;
        }
    }
    return false;
}

bool AReedGameMode::TryWeave(AReedPlayer* Player)
{
    if (!Player || Player != GetPlayerForSlot(Player->Slot) || Player->IsMounted()
        || !Basket || Basket->GetStage() != EReedBasketStage::Gathered
        || !Basket->IsInReach(Player) || !Bridge->CanAdvanceBasket(Player->Slot)) return false;

    Bridge->AdvanceBasket(Player->Slot);
    return true;
}

void AReedGameMode::OnBasketScored(int32 Slot)
{
    Bridge->RecordBasketScore(Slot);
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
