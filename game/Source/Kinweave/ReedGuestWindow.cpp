#include "ReedGuestWindow.h"

#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/GameViewportClient.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "ReedPlayer.h"
#include "Rendering/DrawElements.h"
#include "Slate/SceneViewport.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SWindow.h"

namespace
{
class SReedGuestViewport : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SReedGuestViewport) {}
        SLATE_ARGUMENT(UTextureRenderTarget2D*, Target)
        SLATE_ARGUMENT(UGameViewportClient*, MainViewport)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs)
    {
        Target = InArgs._Target;
        MainViewport = InArgs._MainViewport;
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

    virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override
    {
        if (UGameViewportClient* VP = MainViewport.Get(); VP && VP->Viewport)
        {
            const EInputEvent Event = InKeyEvent.IsRepeat() ? IE_Repeat : IE_Pressed;
            const FInputKeyEventArgs EventArgs(
                VP->Viewport,
                InKeyEvent.GetInputDeviceId(),
                InKeyEvent.GetKey(),
                Event,
                InKeyEvent.GetEventTimestamp());
            VP->InputKey(EventArgs);
        }
        return FReply::Handled();
    }

    virtual FReply OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override
    {
        if (UGameViewportClient* VP = MainViewport.Get(); VP && VP->Viewport)
        {
            const FInputKeyEventArgs EventArgs(
                VP->Viewport,
                InKeyEvent.GetInputDeviceId(),
                InKeyEvent.GetKey(),
                IE_Released,
                InKeyEvent.GetEventTimestamp());
            VP->InputKey(EventArgs);
        }
        return FReply::Handled();
    }

    virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
    {
        if (UGameViewportClient* VP = MainViewport.Get(); VP && VP->Viewport)
        {
            const FInputKeyEventArgs EventArgs(
                VP->Viewport,
                MouseEvent.GetInputDeviceId(),
                MouseEvent.GetEffectingButton(),
                IE_Pressed,
                MouseEvent.GetEventTimestamp());
            VP->InputKey(EventArgs);
        }
        return FReply::Handled();
    }

    virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
    {
        if (UGameViewportClient* VP = MainViewport.Get(); VP && VP->Viewport)
        {
            const FInputKeyEventArgs EventArgs(
                VP->Viewport,
                MouseEvent.GetInputDeviceId(),
                MouseEvent.GetEffectingButton(),
                IE_Released,
                MouseEvent.GetEventTimestamp());
            VP->InputKey(EventArgs);
        }
        return FReply::Handled();
    }

private:
    TWeakObjectPtr<UTextureRenderTarget2D> Target;
    TWeakObjectPtr<UGameViewportClient> MainViewport;
    mutable FSlateBrush Brush;
    mutable FIntPoint LastSize;
};
}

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
            SNew(SReedGuestViewport)
            .Target(RenderTarget)
            .MainViewport(World->GetGameViewport())
        ];
    GuestSlateWindow->SetOnWindowClosed(FOnWindowClosed::CreateUObject(this, &UReedGuestWindow::HandleWindowClosed));
    FSlateApplication::Get().AddWindow(GuestSlateWindow.ToSharedRef());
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
}

void UReedGuestWindow::Close()
{
    if (bIsClosing)
    {
        return;
    }
    bIsClosing = true;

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
