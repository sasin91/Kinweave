#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ReedPlayer.generated.h"

enum class EReedSaveStatus : uint8;
class AReedBasket;
class AReedInstrument;
class AReedMat;
class AReedWyrm;
class UAudioComponent;
class SReedControlsOverlay;
class UCameraComponent;
class UReedCameraRig;
class UReedLocomotion;
class USpringArmComponent;
class UStaticMeshComponent;
struct FReedVrykulAnimState;

UENUM()
enum class EReedIntent : uint8
{
    Interact,
    Retrieve,
    Throw,
    Kick,
    Mat,
    Mount,
    CallWyrm,
    Dismount
};

UENUM()
enum class EReedFlightAction : uint8
{
    Wingbeat,
    GustSurge
};

UCLASS()
class KINWEAVE_API AReedPlayer : public ACharacter
{
    GENERATED_BODY()

public:
    AReedPlayer(const FObjectInitializer& ObjectInitializer);

    UPROPERTY(ReplicatedUsing = OnRep_Slot, BlueprintReadOnly, Category = "Reedwake")
    int32 Slot = 0;

    UPROPERTY(ReplicatedUsing = OnRep_MountedWyrm, BlueprintReadOnly, Category = "Windriding")
    TObjectPtr<AReedWyrm> MountedWyrm;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Windriding")
    float FlightSpeed = 0.f;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Windriding")
    float FlightPitch = 0.f;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Windriding")
    float Vigor = 3.f;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Windriding")
    bool bTailwind = false;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Windriding")
    float BankAngle = 0.f;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Windriding")
    float WingbeatVisualTimer = 0.f;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Windriding")
    float DashQuirkTimer = 0.f;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Reedwake")
    bool bSprinting = false;

    void AssignSlot(int32 InSlot);
    virtual void UnPossessed() override;

    UFUNCTION(BlueprintCallable, Category = "Reedwake")
    void Interact();

    UFUNCTION(BlueprintCallable, Category = "Reedwake")
    void Retrieve();

    UFUNCTION(BlueprintCallable, Category = "Reedwake")
    void ThrowBall();

    UFUNCTION(BlueprintCallable, Category = "Reedwake")
    void Kick();

    UFUNCTION(BlueprintCallable, Category = "Reedwake")
    void ToggleMat();

    UFUNCTION(BlueprintCallable, Category = "Windriding")
    void ToggleMount();

    UFUNCTION(BlueprintCallable, Category = "Windriding")
    void CallWyrm();

    void CompleteWyrmPickup(AReedWyrm* Wyrm);

    UFUNCTION(BlueprintCallable, Category = "Windriding")
    void Dismount();

    UFUNCTION(BlueprintCallable, Category = "Windriding")
    void Wingbeat();

    UFUNCTION(BlueprintCallable, Category = "Windriding")
    void GustSurge();

    UFUNCTION(BlueprintCallable, Category = "Reedwake")
    void ReturnToClearing();

    UFUNCTION(BlueprintCallable, Category = "Reedwake")
    void SetSprinting(bool bInSprinting);

    // Held instrument input. Main is the throw button, high is the kick button.
    void PressNote(bool bHigh);
    void ReleaseNote(bool bHigh);
    AReedInstrument* GetHeldInstrument() const;

    void SetMouseSensitivity(float Value) { MouseSensitivity = FMath::Clamp(Value, 0.50f, 2.00f); }
    float GetMouseSensitivity() const { return MouseSensitivity; }
    void SetInvertLookY(bool bInvert) { bInvertLookY = bInvert; }
    bool IsInvertLookY() const { return bInvertLookY; }
    void SetGameMenuOpen(bool bOpen) { bGameMenuOpen = bOpen; }
    bool IsGameMenuOpen() const { return bGameMenuOpen; }
    bool IsClientOverlayVisible() const { return bClientOverlayVisible; }

    bool IsMounted() const { return MountedWyrm != nullptr; }
    float GetVigor() const { return Vigor; }
    bool IsTailwind() const { return bTailwind; }

    UCameraComponent* GetViewCamera() const { return ViewCamera; }
    UReedCameraRig* GetCameraRig() const { return CameraRig; }

    UReedLocomotion* GetLocomotion() const;
    // Anything attached to a rider on foot is in their hands.
    bool IsHoldingItem() const;
    virtual bool CanJumpWhileFalling() const override;

    // Pose state for tests. A planted sole should not move over the ground.
    bool IsFootPlanted(bool bLeft) const { return bLeft ? bLeftPlanted : bRightPlanted; }
    FVector GetSoleLocation(bool bLeft) const;
    // What every menu does, whichever window or machine shows it. The caller adds the character pane and HUD actions.
    static struct FReedMenuCallbacks MakeMenuCallbacks(UWorld* World, TFunction<AReedPlayer*()> GetPlayer, TFunction<void()> CloseMenu);
    void SetDrawnOffset(const FVector& WorldOffset, const FQuat& Turn);
    float GetGaitCycles() const { return WalkPhase / UE_TWO_PI; }
    FReedVrykulAnimState GetVrykulAnimState() const;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void OnRep_Controller() override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    UFUNCTION(NetMulticast, Unreliable)
    void SoundHorn();

    void MountWyrm(AReedWyrm* Wyrm);
    void MountNearestWyrm();

    UPROPERTY()
    TObjectPtr<UAudioComponent> HornCall;

    UPROPERTY()
    TObjectPtr<USceneComponent> Horn;

    double NextCallAt = 0;
    float HornPoseRemaining = 0.f;

    UFUNCTION(Server, Reliable)
    void ServerPlay(EReedIntent Intent);

    UFUNCTION(Server, Reliable)
    void ServerFlightAction(EReedFlightAction Action);

    UFUNCTION(Server, Reliable)
    void ServerReturnToClearing();

    UFUNCTION()
    void OnRep_Slot();

    UFUNCTION()
    void OnRep_MountedWyrm();

    void BuildVrykulVisuals();
    void ApplyFlightAction(EReedFlightAction Action);
    void DismountWyrm();
    void UpdateFlightOverlay(float DeltaSeconds);
    void UpdateRiderPosture(float DeltaSeconds);
    void UpdateGait(float DeltaSeconds);
    void PoseLegs(float DeltaSeconds, float KickAlpha);
    void UpdateOnFoot(float DeltaSeconds);
    void FaceAim();
    void MoveOnFoot(float Forward, float Right);
    void JumpOrWingbeatPressed();
    void JumpOrWingbeatReleased();
    void OnSprintOrSurgePressed();
    void OnSprintReleased();
    void ToggleGamepadSprint();
    void KickOrGustSurge();
    void ThrowOrGustSurge();
    void ThrowReleased() { ReleaseNote(false); }
    void KickReleased() { ReleaseNote(true); }

    UPROPERTY()
    TObjectPtr<UReedCameraRig> CameraRig;

    UPROPERTY()
    TObjectPtr<USpringArmComponent> CameraArm;

    UPROPERTY()
    TObjectPtr<UCameraComponent> ViewCamera;

    UPROPERTY()
    TObjectPtr<USceneComponent> DrawnRoot; // Eases a partner's whole body over network corrections.

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> RiderBody;

    UPROPERTY()
    TObjectPtr<USceneComponent> ChestPivot;

    UPROPERTY()
    TObjectPtr<USceneComponent> HeadPivot;

    UPROPERTY()
    TObjectPtr<USceneComponent> CloakPivot;

    UPROPERTY()
    TObjectPtr<USceneComponent> LeftArm;

    UPROPERTY()
    TObjectPtr<USceneComponent> LeftForearm;

    UPROPERTY()
    TObjectPtr<USceneComponent> RightArm;

    UPROPERTY()
    TObjectPtr<USceneComponent> RightForearm;

    UPROPERTY()
    TObjectPtr<USceneComponent> LeftLeg;

    UPROPERTY()
    TObjectPtr<USceneComponent> LeftShin;

    UPROPERTY()
    TObjectPtr<USceneComponent> RightLeg;

    UPROPERTY()
    TObjectPtr<USceneComponent> RightShin;

    UPROPERTY()
    TObjectPtr<UMeshComponent> Tunic;

    UPROPERTY()
    TObjectPtr<UMeshComponent> CloakMesh;

    void LookUp(float Value);
    void TurnRight(float Value);
    void ZoomCamera(float Value);
    bool IsSplitScreenGuest() const;
    void EnsureClientOverlay();
    void ToggleControlsOverlay();
    void ToggleCharacterPane();
    void HandleEscape();
    void SetClientGameMenuVisible(bool bVisible);
    void RefreshClientMenuOptions();
    TSharedPtr<SReedControlsOverlay> ClientOverlay;
    bool bClientOverlayVisible = true;
    bool bClientCharacterPaneVisible = false;
    bool bGameMenuOpen = false;
    float MouseSensitivity = 1.0f;
    bool bInvertLookY = false;
    bool bSprintKeyDown = false;
    bool bGamepadSprintToggled = false;
    float JumpBufferTimer = 0.f;
    float AimFacingTimer = 0.f;
    bool bWasFallingOnFoot = false;
    float LandingDipTimer = 0.f;
    float LandingDipDepth = 0.f;
    float FallSpeed = 0.f;
    float MountBlendAlpha = 1.f;
    double NextPlayAt = 0;
    double NextReturnAt = 0;
    float LastAimYaw = 0.f;
    bool bHasLastAimYaw = false;
    float WalkPhase = 0.f;
    float CurrentRiderPitch = 0.f;
    float CurrentRiderRoll = 0.f;
    float CurrentLeftArmPitch = 0.f;
    float CurrentRightArmPitch = 0.f;
    float CurrentLeftArmYaw = 0.f;
    float CurrentRightArmYaw = 0.f;
    float CurrentLeftLegPitch = 0.f;
    float CurrentRightLegPitch = 0.f;
    float CurrentLegRoll = 0.f;
    float CurrentChestYaw = 0.f;
    float CurrentChestPitch = 0.f;
    float CurrentHeadYaw = 0.f;
    float CurrentCloakPitch = -8.f;
    float CurrentLeftKnee = 0.f;
    float CurrentRightKnee = 0.f;
    float CurrentLeftElbow = 12.f;
    float CurrentRightElbow = 12.f;
    float PrevGroundYaw = 0.f;
    bool bHasPrevGroundYaw = false;
    FVector PrevGroundVelocity = FVector::ZeroVector;
    FVector PrevDrawnLocation = FVector::ZeroVector;
    FVector GaitVelocity = FVector::ZeroVector; // Local to the actor, smoothed.
    float GaitTurnRate = 0.f;                   // rad/s
    float GaitWeight = 0.f;
    float AirWeight = 0.f;
    float LegBlend = 1.f;
    float ArmFreedom = 1.f;
    float HipYaw = 0.f;
    float SwingForward = 0.f; // 1 when the left foot is furthest forward.
    float RunAlpha = 0.f;
    float GaitDuty = 0.5f;
    float GaitCadence = 0.f;                    // Cycles per second.
    float GaitBob = 0.f;
    float HipDrop = 0.f;
    FVector2D Lean = FVector2D::ZeroVector;     // X pitch, Y roll.
    FVector2D LeanVelocity = FVector2D::ZeroVector;
    bool bBackpedalling = false;
    bool bLeftPlanted = true;
    bool bRightPlanted = true;
    int32 BuiltVisualSlot = 0;
    float ActionAnimTimer = 0.f;
    uint8 ActionAnimKind = 0; // 0=None, 1=Throw, 2=Kick, 3=Interact
    bool bDiscoveredPlay = false;
    bool bDiscoveredMatOnClay = false;
    bool bDiscoveredTailwind = false;
    bool bDiscoveredThermal = false;
    float HudUpdateCooldown = 0.f;
    bool bHasFlightOverlayState = false;
    bool bLastOverlayMounted = false;
    int32 LastOverlayVigor = -1;
    bool bLastOverlayTailwind = false;
    bool bLastOverlayDashActive = false;
    bool bLastOverlayHasWyrm = false;
    FString LastOverlayWyrmName;
    int32 LastOverlaySpeed = -1;
    TWeakObjectPtr<AReedBasket> CampBasket;
    EReedSaveStatus LastSaveStatus{};
    int32 LastBasketSteps = -1;
    bool bLastOverlayPlay = false;
    bool bLastOverlayMat = false;
    bool bLastOverlaySense = false;
    bool bLastOverlayTailDisc = false;
    bool bLastOverlayThermal = false;
    uint8 LastOverlayInstrument = 0;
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
        WindWalkWyrm,
        WindLaunch,
        WindDive,
        WindThermal,
        WindSurge,
        WindAutoLand,
        WindDismount,
        LocoSprint,
        LocoJump,
        LocoReturn,
        Done
    };

    void SmokeStep();
    FString Scenario, LastResponse[2];
    int32 Samples = 0;
    int32 LastHolder = -1;
    int32 LastBasketStage = -1;
    bool bSawIncomingWyrm = false;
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
    double ThermalStartZ = 0.0;
    bool bInSmokeThermal = false;
    int32 WindActionCooldown = 0;

    // Suites that measure every frame, after all actors have ticked. State lives in ReedPlayerSmoke.cpp.
    struct FSmokeProbe;
    TSharedPtr<FSmokeProbe> Probe;
    void SmokeFrame(float DeltaSeconds);
    void SmokeFeel(APlayerController* PC, float DeltaSeconds);
    void SmokeFeelWatch(float DeltaSeconds);
    void SmokeZoom(APlayerController* PC);
    void SmokeJam(APlayerController* PC);
    void SmokeJamRefusals(APlayerController* PC);
    bool SmokeSteer(const FVector& Point, double StopAt);
#endif
};
