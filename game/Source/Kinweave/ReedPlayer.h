#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ReedPlayer.generated.h"

class AReedMat;
class SReedControlsOverlay;
class UCameraComponent;
class UStaticMeshComponent;

UENUM()
enum class EReedIntent : uint8
{
    Retrieve,
    Throw,
    Kick,
    Mat
};

UCLASS()
class KINWEAVE_API AReedPlayer : public ACharacter
{
    GENERATED_BODY()

public:
    AReedPlayer();

    UPROPERTY(ReplicatedUsing = OnRep_Slot, BlueprintReadOnly, Category = "Reedwake")
    int32 Slot = 0;

    void AssignSlot(int32 InSlot);
    virtual void UnPossessed() override;

    UFUNCTION(BlueprintCallable, Category = "Reedwake")
    void Retrieve();

    UFUNCTION(BlueprintCallable, Category = "Reedwake")
    void ThrowBall();

    UFUNCTION(BlueprintCallable, Category = "Reedwake")
    void Kick();

    UFUNCTION(BlueprintCallable, Category = "Reedwake")
    void ToggleMat();

    UCameraComponent* GetViewCamera() const { return ViewCamera; }

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void OnRep_Controller() override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    UFUNCTION(Server, Reliable)
    void ServerPlay(EReedIntent Intent);

    UFUNCTION()
    void OnRep_Slot();

    UPROPERTY()
    TObjectPtr<UCameraComponent> ViewCamera;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Tunic;

    void LookUp(float Value);
    bool IsSplitScreenGuest() const;
    void EnsureClientOverlay();
    void ToggleControlsOverlay();
    TSharedPtr<SReedControlsOverlay> ClientOverlay;
    bool bClientOverlayVisible = true;
    double NextPlayAt = 0;
#if WITH_EDITOR
    enum class ESmokePhase : uint8
    {
        WaitPlayers,
        Contest,
        HoldToThrowFirst,
        WaitFirstPass,
        ChaseAndReturn,
        HoldToThrowReturn,
        WaitPartnerReturn,
        SplitGuestGrabForDrop,
        SplitWaitGuestDrop,
        SurfaceWalkClay,
        SurfacePickupMat,
        SurfaceCarryMatToClay,
        SurfaceWalkOntoMat,
        SurfaceFetchBallForMat,
        SurfaceAimThrowToMat,
        SurfaceWatchMatCatch,
        SurfaceFetchBallForShallows,
        SurfaceCarryBallToShallows,
        SurfaceWatchShallowsDrift,
        CurrentSenseJump,
        CurrentSenseFetchBall,
        CurrentSenseThrowInShallows,
        CurrentSenseWaitLearned,
        CurrentUseWalkFord,
        CurrentUseGatherForage,
        CurrentUseWaitSurgeWarn,
        Done
    };

    void SmokeStep();
    FString Scenario, LastResponse[2];
    int32 Samples = 0;
    int32 LastHolder = -1;
    bool bSawFlight = false;
    ESmokePhase SmokePhase = ESmokePhase::WaitPlayers;
    int32 PhaseTicks = 0;
    bool bSawPartnerHold = false;
    bool bGrabbedForDrop = false;
    bool bSawPipTap = false;
    bool bLoggedTapReturn = false;
    double MaxDistBeforeTap = 0.0;
    int32 TapSettleTicks = 0;
    bool bLoggedTapSettled = false;
    bool bSawPipCrouch = false;
    int32 CancelVerifyTicks = 0;
    bool bLoggedCancelVerified = false;
    TWeakObjectPtr<AActor> SmokeMoveTarget;
    bool bHasSmokeMovePoint = false;
    FVector SmokeMovePoint = FVector::ZeroVector;
    TWeakObjectPtr<AReedMat> PlacedMat;
    bool bSawShallows = false;
    double ShallowsStartY = 0.0;
#endif
};
