#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "ReedGuestWindow.generated.h"

class AReedPlayer;
class SReedControlsOverlay;
class SReedGuestViewport;
class SWindow;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
struct FReedHudState;
struct FReedMenuCallbacks;
struct FReedMenuOptions;

UCLASS()
class KINWEAVE_API UReedGuestWindow : public UObject
{
    GENERATED_BODY()

public:
    void Open(UWorld* World, AReedPlayer* GuestPlayer);
    void Close();
    void SetOverlayVisible(bool bVisible);
    void SetCharacterPaneVisible(bool bVisible);
    void ShowOptions(int32 Tab);
    // The person closed the window, rather than the game.
    FSimpleDelegate OnClosedByPlayer;
    void SetMenuCallbacks(const FReedMenuCallbacks& InCallbacks);
    void SetMenuOptions(const FReedMenuOptions& InOptions);
    void SetGameMenuVisible(bool bVisible);
    void UpdateHud(const FReedHudState& State);
    void SetFlightStatus(bool bMounted, float Vigor, bool bTailwind);

private:
    void HandleWindowClosed(const TSharedRef<SWindow>& Window);

    UPROPERTY()
    TObjectPtr<UTextureRenderTarget2D> RenderTarget;

    UPROPERTY()
    TObjectPtr<USceneCaptureComponent2D> Capture;

    TSharedPtr<SWindow> GuestSlateWindow;
    TSharedPtr<SReedGuestViewport> GuestViewport;
    TSharedPtr<SReedControlsOverlay> OverlayWidget;
    bool bIsClosing = false;
};
