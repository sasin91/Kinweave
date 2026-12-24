#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "ReedGuestWindow.generated.h"

class AReedPlayer;
class SReedControlsOverlay;
class SWindow;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
struct FReedHudState;

UCLASS()
class KINWEAVE_API UReedGuestWindow : public UObject
{
    GENERATED_BODY()

public:
    void Open(UWorld* World, AReedPlayer* GuestPlayer);
    void Close();
    void SetOverlayVisible(bool bVisible);
    void SetCharacterPaneVisible(bool bVisible);
    void UpdateHud(const FReedHudState& State);
    void SetFlightStatus(bool bMounted, float Vigor, bool bTailwind);

private:
    void HandleWindowClosed(const TSharedRef<SWindow>& Window);

    UPROPERTY()
    TObjectPtr<UTextureRenderTarget2D> RenderTarget;

    UPROPERTY()
    TObjectPtr<USceneCaptureComponent2D> Capture;

    TSharedPtr<SWindow> GuestSlateWindow;
    TSharedPtr<SReedControlsOverlay> OverlayWidget;
    bool bIsClosing = false;
};
