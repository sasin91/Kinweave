#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "ReedGuestWindow.generated.h"

class AReedPlayer;
class SWindow;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

UCLASS()
class KINWEAVE_API UReedGuestWindow : public UObject
{
    GENERATED_BODY()

public:
    void Open(UWorld* World, AReedPlayer* GuestPlayer);
    void Close();

private:
    void HandleWindowClosed(const TSharedRef<SWindow>& Window);

    UPROPERTY()
    TObjectPtr<UTextureRenderTarget2D> RenderTarget;

    UPROPERTY()
    TObjectPtr<USceneCaptureComponent2D> Capture;

    TSharedPtr<SWindow> GuestSlateWindow;
    bool bIsClosing = false;
};
