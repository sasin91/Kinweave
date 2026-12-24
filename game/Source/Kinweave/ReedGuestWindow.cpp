#include "ReedGuestWindow.h"

#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "ReedControlsOverlay.h"
#include "ReedGameMode.h"
#include "ReedPlayer.h"
#include "Rendering/DrawElements.h"
#include "Slate/SceneViewport.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SWindow.h"

#if WITH_EDITOR
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"

// Inspect the scene below the HUD. A working Slate overlay can hide a completely black world.
static void CheckReedView(const TSharedPtr<SWindow>& Window, const TCHAR* Name)
{
    TArray<FColor> Pixels;
    FIntVector Size;
    if (!Window || !FSlateApplication::Get().TakeScreenshot(Window.ToSharedRef(), Pixels, Size)
        || Size.X < 320 || Size.Y < 320 || Pixels.Num() != Size.X * Size.Y) return;

    int32 Lit = 0;
    int32 Samples = 0;
    for (int32 Y = Size.Y / 3; Y < Size.Y * 2 / 3; ++Y)
    {
        for (int32 X = Size.X / 4; X < Size.X * 3 / 4; ++X)
        {
            const FColor Pixel = Pixels[Y * Size.X + X];
            if (FMath::Max3(Pixel.R, Pixel.G, Pixel.B) > 24) ++Lit;
            ++Samples;
        }
    }
    for (FColor& Pixel : Pixels) Pixel.A = 255;
    const FString Path = FPaths::ProjectSavedDir() / TEXT("ReedTest") / FString(Name) + TEXT(".png");
    const bool bSaved = FImageUtils::SaveImageByExtension(*Path, FImageView(Pixels.GetData(), Size.X, Size.Y));
    UE_LOG(LogTemp, Display, TEXT("ReedTest %s lit=%d/%d saved=%d"), Name, Lit, Samples, bSaved);
}
#endif

class SReedGuestViewport : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SReedGuestViewport) {}
        SLATE_ARGUMENT(UTextureRenderTarget2D*, Target)
        SLATE_ARGUMENT(UGameViewportClient*, MainViewport)
        SLATE_ARGUMENT(APlayerController*, GuestController)
        SLATE_ARGUMENT(AReedGameMode*, GameMode)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs)
    {
        Target = InArgs._Target;
        MainViewport = InArgs._MainViewport;
        GuestController = InArgs._GuestController;
        GameMode = InArgs._GameMode;
        LastSize = FIntPoint(1280, 720);
        if (UTextureRenderTarget2D* RT = Target.Get())
        {
            Brush.SetResourceObject(RT);
            Brush.SetImageSize(FVector2f(1280.f, 720.f));
        }
    }

    virtual FVector2D ComputeDesiredSize(float) const override
    {
        return FVector2D(1280.0, 720.0);
    }

    virtual bool SupportsKeyboardFocus() const override
    {
        return true;
    }

    virtual int32 OnPaint(
        const FPaintArgs& Args,
        const FGeometry& AllottedGeometry,
        const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements,
        int32 LayerId,
        const FWidgetStyle& InWidgetStyle,
        bool bParentEnabled) const override
    {
        if (UTextureRenderTarget2D* RT = Target.Get())
        {
            const FVector2D LocalSize = AllottedGeometry.GetLocalSize();
            if (LocalSize.X >= 1.0 && LocalSize.Y >= 1.0)
            {
                const int32 W = FMath::Clamp(FMath::RoundToInt(LocalSize.X), 320, 3840);
                const int32 H = FMath::Clamp(FMath::RoundToInt(LocalSize.Y), 320, 3840);
                if (LastSize.X != W || LastSize.Y != H)
                {
                    LastSize = FIntPoint(W, H);
                    RT->ResizeTarget(static_cast<uint32>(W), static_cast<uint32>(H));
                }
                if (Brush.GetResourceObject() != RT)
                {
                    Brush.SetResourceObject(RT);
                }
                Brush.SetImageSize(FVector2f(static_cast<float>(W), static_cast<float>(H)));
                FSlateDrawElement::MakeBox(
                    OutDrawElements,
                    LayerId,
                    AllottedGeometry.ToPaintGeometry(),
                    &Brush,
                    ESlateDrawEffect::NoBlending | ESlateDrawEffect::IgnoreTextureAlpha);
            }
        }
        return LayerId + 1;
    }

    virtual TOptional<EMouseCursor::Type> GetCursor() const override
    {
        return bMouseCaptured ? EMouseCursor::None : EMouseCursor::Default;
    }

    virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override
    {
        if (InKeyEvent.GetKey() == EKeys::Escape && !InKeyEvent.IsRepeat())
        {
            if (AReedGameMode* Mode = GameMode.Get())
            {
                Mode->HandleEscape(2);
                if (Mode->IsGameMenuVisible(2))
                {
                    ReleaseCaptureAndFlush();
                    return FReply::Handled().ReleaseMouseCapture().ReleaseMouseLock();
                }
            }
            return FReply::Handled();
        }
        if (AReedGameMode* Mode = GameMode.Get(); Mode && Mode->IsGameMenuVisible(2))
        {
            return FReply::Handled();
        }
        const EInputEvent Event = InKeyEvent.IsRepeat() ? IE_Repeat : IE_Pressed;
        DispatchKey(InKeyEvent.GetKey(), Event, InKeyEvent.GetEventTimestamp());
        return FReply::Handled();
    }

    virtual FReply OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override
    {
        if (AReedGameMode* Mode = GameMode.Get(); Mode && Mode->IsGameMenuVisible(2))
        {
            return FReply::Handled();
        }
        DispatchKey(InKeyEvent.GetKey(), IE_Released, InKeyEvent.GetEventTimestamp());
        return FReply::Handled();
    }

    virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
    {
        if (AReedGameMode* Mode = GameMode.Get(); Mode && Mode->IsGameMenuVisible(2))
        {
            return FReply::Handled();
        }
        if (!bMouseCaptured)
        {
            bMouseCaptured = true;
            return FReply::Handled()
                .SetUserFocus(SharedThis(this), EFocusCause::Mouse)
                .CaptureMouse(SharedThis(this))
                .LockMouseToWidget(SharedThis(this))
                .UseHighPrecisionMouseMovement(SharedThis(this));
        }
        DispatchKey(MouseEvent.GetEffectingButton(), IE_Pressed, MouseEvent.GetEventTimestamp());
        return FReply::Handled();
    }

    void ReleaseCaptureAndFlush()
    {
        bMouseCaptured = false;
        if (APlayerController* PC = GuestController.Get())
        {
            PC->FlushPressedKeys();
        }
    }

    virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
    {
        if (bMouseCaptured)
        {
            DispatchKey(MouseEvent.GetEffectingButton(), IE_Released, MouseEvent.GetEventTimestamp());
        }
        return FReply::Handled();
    }

    virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
    {
        if (bMouseCaptured)
        {
            if (APlayerController* PC = GuestController.Get())
            {
                const FVector2D Delta = MouseEvent.GetCursorDelta();
                if (!Delta.IsNearlyZero())
                {
                    const FInputDeviceId Device = GetGuestInputDevice(PC);
                    FViewport* Viewport = nullptr;
                    if (UGameViewportClient* VP = MainViewport.Get()) Viewport = VP->Viewport;
                    const float Dt = FApp::GetDeltaTime();
                    if (Delta.X != 0.0)
                    {
                        FInputKeyEventArgs XArgs(Viewport, Device, EKeys::MouseX, static_cast<float>(Delta.X), Dt, 1, MouseEvent.GetEventTimestamp());
                        XArgs.ControllerId = 1;
                        PC->InputKey(XArgs);
                    }
                    if (Delta.Y != 0.0)
                    {
                        FInputKeyEventArgs YArgs(Viewport, Device, EKeys::MouseY, static_cast<float>(-Delta.Y), Dt, 1, MouseEvent.GetEventTimestamp());
                        YArgs.ControllerId = 1;
                        PC->InputKey(YArgs);
                    }
                }
            }
        }
        return FReply::Handled();
    }

    // Slate sends the wheel to the capturing window, or to the hovered one when nothing is captured.
    virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
    {
        if (AReedGameMode* Mode = GameMode.Get(); Mode && Mode->IsGameMenuVisible(2))
        {
            return FReply::Handled();
        }
        if (APlayerController* PC = GuestController.Get())
        {
            FViewport* Viewport = nullptr;
            if (UGameViewportClient* VP = MainViewport.Get()) Viewport = VP->Viewport;
            FInputKeyEventArgs Args(Viewport, GetGuestInputDevice(PC), EKeys::MouseWheelAxis,
                MouseEvent.GetWheelDelta(), FApp::GetDeltaTime(), 1, MouseEvent.GetEventTimestamp());
            Args.ControllerId = 1;
            PC->InputKey(Args);
        }
        return FReply::Handled();
    }

    virtual void OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override
    {
        bMouseCaptured = false;
        if (APlayerController* PC = GuestController.Get())
        {
            PC->FlushPressedKeys();
        }
        SLeafWidget::OnMouseCaptureLost(CaptureLostEvent);
    }

    virtual void OnFocusLost(const FFocusEvent& InFocusEvent) override
    {
        bMouseCaptured = false;
        if (APlayerController* PC = GuestController.Get())
        {
            PC->FlushPressedKeys();
        }
        SLeafWidget::OnFocusLost(InFocusEvent);
    }

private:
    static FInputDeviceId GetGuestInputDevice(APlayerController* PC)
    {
        IPlatformInputDeviceMapper& Mapper = IPlatformInputDeviceMapper::Get();
        if (ULocalPlayer* LP = PC ? PC->GetLocalPlayer() : nullptr)
        {
            const FPlatformUserId User = LP->GetPlatformUserId();
            if (User.IsValid())
            {
                FInputDeviceId Device = Mapper.GetPrimaryInputDeviceForUser(User);
                if (!Device.IsValid())
                {
                    Device = Mapper.AllocateNewInputDeviceId();
                    Mapper.Internal_MapInputDeviceToUser(Device, User, EInputDeviceConnectionState::Connected);
                }
                return Device;
            }
        }
        return Mapper.GetDefaultInputDevice();
    }

    void DispatchKey(const FKey& Key, EInputEvent Event, uint64 Timestamp) const
    {
        if (Key == EKeys::F1 && Event == IE_Pressed)
        {
            if (AReedGameMode* Mode = GameMode.Get())
            {
                Mode->ToggleControlsOverlay();
            }
            return;
        }
        if (Key == EKeys::Tab && Event == IE_Pressed)
        {
            if (AReedGameMode* Mode = GameMode.Get())
            {
                Mode->ToggleCharacterPane(2);
            }
            return;
        }
        if (APlayerController* PC = GuestController.Get())
        {
            FViewport* Viewport = nullptr;
            if (UGameViewportClient* VP = MainViewport.Get()) Viewport = VP->Viewport;
            FInputKeyEventArgs EventArgs(Viewport, GetGuestInputDevice(PC), Key, Event, Timestamp);
            EventArgs.ControllerId = 1;
            PC->InputKey(EventArgs);
        }
    }

    TWeakObjectPtr<UTextureRenderTarget2D> Target;
    TWeakObjectPtr<UGameViewportClient> MainViewport;
    TWeakObjectPtr<APlayerController> GuestController;
    TWeakObjectPtr<AReedGameMode> GameMode;
    mutable FSlateBrush Brush;
    mutable FIntPoint LastSize;
    bool bMouseCaptured = false;
};

void UReedGuestWindow::Open(UWorld* World, AReedPlayer* GuestPlayer)
{
    if (!FSlateApplication::IsInitialized() || !FApp::CanEverRender() ||
        !World || !GuestPlayer || !GuestPlayer->GetViewCamera())
    {
        return;
    }

    Close();

    RenderTarget = NewObject<UTextureRenderTarget2D>(this);
    RenderTarget->RenderTargetFormat = RTF_RGBA8_SRGB;
    // Match the main viewport's display gamma when Slate samples the LDR capture.
    RenderTarget->TargetGamma = 2.2f;
    RenderTarget->InitAutoFormat(1280, 720);
    RenderTarget->UpdateResourceImmediate(true);

    Capture = NewObject<USceneCaptureComponent2D>(GuestPlayer);
    Capture->SetupAttachment(GuestPlayer->GetViewCamera());
    Capture->CaptureSource = SCS_FinalColorLDR;
    Capture->bCaptureEveryFrame = true;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = true;
    Capture->FOVAngle = GuestPlayer->GetViewCamera()->FieldOfView;
    Capture->TextureTarget = RenderTarget;
    Capture->RegisterComponent();

    GuestSlateWindow = SNew(SWindow)
        .Title(FText::FromString(TEXT("Kinweave \u2014 Moss (Player 2)")))
        .ClientSize(FVector2D(1280.0, 720.0))
        .AutoCenter(EAutoCenter::None)
        .SupportsMaximize(true)
        .SupportsMinimize(true)
        [
            SNew(SOverlay)
            + SOverlay::Slot()
            [
                SAssignNew(GuestViewport, SReedGuestViewport)
                .Target(RenderTarget)
                .MainViewport(World->GetGameViewport())
                .GuestController(GuestPlayer->GetController<APlayerController>())
                .GameMode(World->GetAuthGameMode<AReedGameMode>())
            ]
            + SOverlay::Slot()
            [
                SAssignNew(OverlayWidget, SReedControlsOverlay)
                .PlayerSlot(2)
            ]
        ];
    GuestSlateWindow->SetOnWindowClosed(FOnWindowClosed::CreateUObject(this, &UReedGuestWindow::HandleWindowClosed));
    FSlateApplication::Get().AddWindow(GuestSlateWindow.ToSharedRef());
#if WITH_EDITOR
    if (FParse::Param(FCommandLine::Get(), TEXT("ReedCloseWindow")))
    {
        FTimerHandle CloseTimer;
        World->GetTimerManager().SetTimer(CloseTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            if (GuestSlateWindow.IsValid()) GuestSlateWindow->RequestDestroyWindow();
        }), 3.f, false);
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("ReedCheckViews")))
    {
        FString Page;
        if (FParse::Value(FCommandLine::Get(), TEXT("ReedMenu="), Page))
        {
            FTimerHandle MenuTimer;
            World->GetTimerManager().SetTimer(MenuTimer, FTimerDelegate::CreateWeakLambda(this, [World, Page]()
            {
                if (AReedGameMode* Mode = World->GetAuthGameMode<AReedGameMode>()) Mode->CheckOptions(Page);
            }), 2.f, false);
        }
        float CheckAt = 4.f;
        FParse::Value(FCommandLine::Get(), TEXT("ReedCheckAt="), CheckAt);
        FTimerHandle Timer;
        World->GetTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this, World]()
        {
            CheckReedView(World->GetGameViewport()->GetWindow(), TEXT("pip-view"));
            CheckReedView(GuestSlateWindow, TEXT("moss-view"));
        }), CheckAt, false);
    }
#endif
}

void UReedGuestWindow::HandleWindowClosed(const TSharedRef<SWindow>& Window)
{
    if (bIsClosing)
    {
        return;
    }
    if (GuestSlateWindow == Window)
    {
        GuestSlateWindow.Reset();
    }
    Close();
    OnClosedByPlayer.ExecuteIfBound();
}

void UReedGuestWindow::SetOverlayVisible(bool bVisible)
{
    if (OverlayWidget.IsValid())
    {
        OverlayWidget->SetChromeVisible(bVisible);
    }
}

void UReedGuestWindow::ShowOptions(int32 Tab)
{
    if (OverlayWidget.IsValid()) OverlayWidget->ShowOptions(Tab);
}

void UReedGuestWindow::SetCharacterPaneVisible(bool bVisible)
{
    if (OverlayWidget.IsValid())
    {
        OverlayWidget->SetCharacterPaneVisible(bVisible);
    }
}

void UReedGuestWindow::SetMenuCallbacks(const FReedMenuCallbacks& InCallbacks)
{
    if (OverlayWidget.IsValid())
    {
        OverlayWidget->SetMenuCallbacks(InCallbacks);
    }
}

void UReedGuestWindow::SetMenuOptions(const FReedMenuOptions& InOptions)
{
    if (OverlayWidget.IsValid())
    {
        OverlayWidget->SetMenuOptions(InOptions);
    }
}

void UReedGuestWindow::SetGameMenuVisible(bool bVisible)
{
    if (GuestViewport.IsValid())
    {
        if (bVisible)
        {
            GuestViewport->ReleaseCaptureAndFlush();
        }
        if (FSlateApplication::IsInitialized())
        {
            if (bVisible)
            {
                FSlateApplication::Get().ReleaseAllPointerCapture();
            }
            FSlateApplication::Get().SetKeyboardFocus(GuestViewport, EFocusCause::SetDirectly);
        }
    }
    if (OverlayWidget.IsValid())
    {
        OverlayWidget->SetGameMenuVisible(bVisible);
    }
}

void UReedGuestWindow::UpdateHud(const FReedHudState& State)
{
    if (OverlayWidget.IsValid())
    {
        OverlayWidget->UpdateHud(State);
    }
}

void UReedGuestWindow::SetFlightStatus(bool bMounted, float Vigor, bool bTailwind)
{
    if (OverlayWidget.IsValid())
    {
        OverlayWidget->SetFlightStatus(bMounted, Vigor, bTailwind, false);
    }
}

void UReedGuestWindow::Close()
{
    if (bIsClosing)
    {
        return;
    }
    bIsClosing = true;

    OverlayWidget.Reset();
    GuestViewport.Reset();
    if (GuestSlateWindow.IsValid())
    {
        TSharedPtr<SWindow> WindowToClose = MoveTemp(GuestSlateWindow);
        WindowToClose->SetOnWindowClosed(FOnWindowClosed());
        WindowToClose->RequestDestroyWindow();
    }
    if (IsValid(Capture))
    {
        if (Capture->IsRegistered())
        {
            Capture->UnregisterComponent();
        }
        Capture->DestroyComponent();
    }
    Capture = nullptr;
    RenderTarget = nullptr;
    bIsClosing = false;
}
