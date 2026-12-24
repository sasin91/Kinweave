#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ReedGameMode.generated.h"

class AReedBall;
class AReedCreature;
class AReedForage;
class AReedMat;
class AReedWyrm;
class SReedControlsOverlay;
class UReedBridge;
class UReedGuestWindow;
struct FInputKeyEventArgs;
struct FReedHudState;

UCLASS()
class KINWEAVE_API AReedGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AReedGameMode();
    virtual void InitGame(const FString& Map, const FString& Options, FString& Error) override;
    virtual void StartPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual FString InitNewPlayer(APlayerController* Player, const FUniqueNetIdRepl& Id,
        const FString& Options, const FString& Portal) override;
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
    virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* Player, const FTransform& Transform) override;
    virtual void Logout(AController* Player) override;

    void OnPlay(int32 Slot, const FString& Action, AReedBall* PlayedBall);
    void SyncCreatureMemories();
    void ToggleControlsOverlay();
    void ToggleCharacterPane(int32 Slot);
    void UpdateHud(int32 Slot, const FReedHudState& State);
    void UpdateFlightOverlay(int32 Slot, bool bMounted, float Vigor, bool bTailwind);

private:
    bool RouteSplitScreenKey(FInputKeyEventArgs& EventArgs);
    UPROPERTY()
    TObjectPtr<UReedBridge> Bridge;

    UPROPERTY()
    TObjectPtr<AReedBall> Ball;

    UPROPERTY()
    TObjectPtr<UReedGuestWindow> GuestWindow;

    UPROPERTY()
    TObjectPtr<AReedMat> Mats[2];

    UPROPERTY()
    TObjectPtr<AReedForage> Forages[2];

    UPROPERTY()
    TObjectPtr<AReedCreature> Creatures[2];

    UPROPERTY()
    TObjectPtr<AReedWyrm> Wyrms[2];

    UPROPERTY()
    TObjectPtr<AActor> Starts[2];

    TWeakObjectPtr<AController> Seats[2];
    TSharedPtr<SReedControlsOverlay> SlotOverlays[2];
    bool bOverlayVisible = true;
    bool bCharacterPaneVisible[2] = { false, false };
    bool bSplitScreenMode = false;
};
