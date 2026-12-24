#include "ReedLocomotion.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "ReedClearing.h"
#include "ReedCreature.h"
#include "ReedPlayer.h"

namespace
{
    // Feel.
    constexpr float SprintBlendTime = 0.2f;
    constexpr float CoyoteTime = 0.14f;
    constexpr float JumpGravityScale = 1.7f;  // 0.69 s in the air, down from 0.90 s.
    constexpr float JumpSpeed = 574.f;        // Apex = 574^2 / (2 * 1.7 * 980) = 98.9 cm.
    constexpr float TravelTurnRate = 720.f;   // deg/s
    constexpr float TravelTurnEase = 16.f;    // Slows the last few degrees of a turn.
    constexpr float TravelTurnMin = 90.f;
    constexpr float AimTurnRate = 900.f;

    // Leg, measured from the meshes in AReedPlayer::BeginPlay.
    constexpr float Thigh = 30.f;
    constexpr float Shin = 39.5f;             // Knee to sole.
    constexpr float LegReach = 68.5f;         // A little short of 69.5 so the knee never locks.

    struct FSurfaceTuning
    {
        float Walk;
        float Sprint;
        float Friction;
        float BrakingFactor;
        float Braking;
        float Acceleration;
    };

    // Grass stops from a walk in 0.14 s and 26 cm. The factor of 2 elsewhere is Unreal's default.
    constexpr FSurfaceTuning Grass{460.f, 680.f, 8.f, 1.f, 1800.f, 2048.f};
    constexpr FSurfaceTuning Clay{480.f, 540.f, 0.65f, 2.f, 160.f, 480.f};
    constexpr FSurfaceTuning Shallows{320.f, 390.f, 3.5f, 2.f, 900.f, 1200.f};
    constexpr FSurfaceTuning GuidedFord{450.f, 580.f, 7.f, 2.f, 1800.f, 1800.f};

    bool HasCurrentSense(const UWorld* World, int32 Slot)
    {
        for (TActorIterator<AReedCreature> It(World); It; ++It)
        {
            if (It->Slot == Slot) return It->bHasCurrentSense;
        }
        return false;
    }

    class FReedSavedMove final : public FSavedMove_Character
    {
        using Super = FSavedMove_Character;

    public:
        bool bSprint = false;
        bool bAim = false;
        float StartSprintBlend = 0.f;
        float StartCoyote = 0.f;

        virtual void Clear() override
        {
            Super::Clear();
            bSprint = bAim = false;
            StartSprintBlend = StartCoyote = 0.f;
        }

        virtual void SetInitialPosition(ACharacter* Character) override
        {
            Super::SetInitialPosition(Character);
            const UReedLocomotion* Move = CastChecked<UReedLocomotion>(Character->GetCharacterMovement());
            bSprint = Move->bWantsToSprint;
            bAim = Move->bFaceAim;
            StartSprintBlend = Move->SprintBlend;
            StartCoyote = Move->CoyoteRemaining;
        }

        virtual void CombineWith(const FSavedMove_Character* OldMove, ACharacter* Character,
            APlayerController* PC, const FVector& OldStartLocation) override
        {
            Super::CombineWith(OldMove, Character, PC, OldStartLocation);
            static_cast<const FReedSavedMove*>(OldMove)->Restore(Character);
        }

        virtual void PrepMoveFor(ACharacter* Character) override
        {
            Super::PrepMoveFor(Character);
            Restore(Character);
        }

        virtual uint8 GetCompressedFlags() const override
        {
            return Super::GetCompressedFlags() | (bSprint ? FLAG_Custom_0 : 0) | (bAim ? FLAG_Custom_1 : 0);
        }

    private:
        void Restore(ACharacter* Character) const
        {
            UReedLocomotion* Move = CastChecked<UReedLocomotion>(Character->GetCharacterMovement());
            Move->SprintBlend = StartSprintBlend;
            Move->CoyoteRemaining = StartCoyote;
        }
    };

    class FReedPrediction final : public FNetworkPredictionData_Client_Character
    {
    public:
        using FNetworkPredictionData_Client_Character::FNetworkPredictionData_Client_Character;
        virtual FSavedMovePtr AllocateNewMove() override { return FSavedMovePtr(new FReedSavedMove()); }
    };
}

ReedGait::FStride ReedGait::StrideFor(float Speed)
{
    FStride Out;
    // 187 cm and 2.5 cycles/s at a 460 walk, 258 cm and 2.6 cycles/s at a 680 sprint.
    Out.Length = 40.f + 0.32f * Speed;
    Out.HalfStance = FMath::Min(20.f + 16.f * FMath::Min(Speed / 680.f, 1.f), 0.325f * Out.Length);
    // Stance covers exactly 2 * HalfStance of ground, which keeps the planted foot still.
    Out.Duty = 2.f * Out.HalfStance / Out.Length;
    return Out;
}

float ReedGait::HipHeightFor(float HalfStance)
{
    return FMath::Sqrt(FMath::Square(LegReach) - FMath::Square(FMath::Min(HalfStance, 45.f)));
}

void ReedGait::SoleAt(float Phase, float Duty, float& OutTravel, float& OutLift)
{
    Phase = FMath::Frac(Phase);
    if (Phase < Duty)
    {
        OutTravel = 1.f - 2.f * Phase / Duty;
        OutLift = 0.f;
        return;
    }
    const float Swing = (Phase - Duty) / (1.f - Duty);
    OutTravel = -FMath::Cos(Swing * PI);
    OutLift = FMath::Sin(FMath::Pow(Swing, 0.8f) * PI); // Peaks early, like a heel kick.
}

ReedGait::FLegPose ReedGait::SolveLeg(const FVector& HipToSole)
{
    const double Reach = FMath::Clamp(HipToSole.Size(), 25., static_cast<double>(LegReach));
    const FVector Target = HipToSole.GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector) * Reach;
    const double Knee = PI - FMath::Acos(FMath::Clamp(
        (Thigh * Thigh + Shin * Shin - Reach * Reach) / (2. * Thigh * Shin), -1., 1.));
    // The bent leg hangs in the XZ plane. Roll it sideways first, then pitch it.
    const double X = -Shin * FMath::Sin(Knee);
    const double Down = Thigh + Shin * FMath::Cos(Knee);
    const double Roll = FMath::Asin(FMath::Clamp(-Target.Y / FMath::Max(Down, 1.), -0.95, 0.95));
    const double Pitch = FMath::Atan2(Target.X, -Target.Z) - FMath::Atan2(X, Down * FMath::Cos(Roll));
    return {static_cast<float>(FMath::RadiansToDegrees(FMath::UnwindRadians(Pitch))),
        static_cast<float>(FMath::RadiansToDegrees(Roll)), static_cast<float>(-FMath::RadiansToDegrees(Knee))};
}

UReedLocomotion::UReedLocomotion()
{
    MaxWalkSpeed = Grass.Walk;
    GravityScale = JumpGravityScale;
    JumpZVelocity = JumpSpeed;
    AirControl = 0.45f;
    bEnablePhysicsInteraction = false;
}

void UReedLocomotion::ApplySurface()
{
    const AReedPlayer* Player = Cast<AReedPlayer>(CharacterOwner);
    if (!Player || !UpdatedComponent || Player->GetLocalRole() == ROLE_SimulatedProxy) return;
    if (MovementMode == MOVE_Flying)
    {
        BrakingFrictionFactor = 2.f;
        return; // AReedPlayer::Tick owns flight.
    }

    const FVector At = UpdatedComponent->GetComponentLocation();
    Surface = AReedClearing::SurfaceAt(GetWorld(), At);
    const FSurfaceTuning* Tuning = &Grass;
    if (Surface == EReedSurface::Clay)
    {
        Tuning = &Clay;
    }
    else if (Surface == EReedSurface::Shallows)
    {
        Tuning = AReedClearing::IsFord(At) && HasCurrentSense(GetWorld(), Player->Slot) ? &GuidedFord : &Shallows;
    }
    MaxWalkSpeed = FMath::Lerp(Tuning->Walk, Tuning->Sprint, SprintBlend);
    GroundFriction = Tuning->Friction;
    BrakingFrictionFactor = Tuning->BrakingFactor;
    BrakingDecelerationWalking = Tuning->Braking;
    MaxAcceleration = Tuning->Acceleration;
}

void UReedLocomotion::ControlledCharacterMove(const FVector& InputVector, float DeltaSeconds)
{
    ApplySurface(); // Input is scaled by MaxAcceleration before the move starts.
    Super::ControlledCharacterMove(InputVector, DeltaSeconds);
}

void UReedLocomotion::UpdateFromCompressedFlags(uint8 Flags)
{
    Super::UpdateFromCompressedFlags(Flags);
    bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
    bFaceAim = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
    ApplySurface(); // MoveAutonomous clamps acceleration straight after this.
}

void UReedLocomotion::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
    Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);
    AReedPlayer* Player = Cast<AReedPlayer>(CharacterOwner);
    if (!Player || Player->GetLocalRole() == ROLE_SimulatedProxy) return;
    if (MovementMode == MOVE_Flying)
    {
        bWantsToSprint = false;
        SprintBlend = 0.f;
    }
    SprintBlend = FMath::FInterpConstantTo(SprintBlend, bWantsToSprint ? 1.f : 0.f, DeltaSeconds, 1.f / SprintBlendTime);
    if (Player->HasAuthority()) Player->bSprinting = bWantsToSprint;
    ApplySurface();
}

void UReedLocomotion::UpdateCharacterStateAfterMovement(float DeltaSeconds)
{
    Super::UpdateCharacterStateAfterMovement(DeltaSeconds);
    CoyoteRemaining = IsMovingOnGround() ? CoyoteTime :
        IsFalling() ? FMath::Max(0.f, CoyoteRemaining - DeltaSeconds) : 0.f;
}

void UReedLocomotion::PhysicsRotation(float DeltaTime)
{
    // A replay has already turned the body once. Flight turns it in AReedPlayer::Tick.
    if (!HasValidData() || !CharacterOwner->GetController() || CharacterOwner->bClientUpdating ||
        !(IsMovingOnGround() || IsFalling()))
    {
        return;
    }

    const float Yaw = UpdatedComponent->GetComponentRotation().Yaw;
    float Target = Yaw;
    float Rate = AimTurnRate;
    if (bFaceAim)
    {
        Target = CharacterOwner->GetControlRotation().Yaw;
    }
    else
    {
        // The river surge nudges an idle player with weak input. It should not turn the body.
        const float Least = Surface == EReedSurface::Shallows ? 0.4f : 0.02f;
        if (Acceleration.Size2D() < Least * GetMaxAcceleration()) return;
        Target = Acceleration.Rotation().Yaw;
        Rate = FMath::Clamp(FMath::Abs(FRotator::NormalizeAxis(Target - Yaw)) * TravelTurnEase, TravelTurnMin, TravelTurnRate);
    }
    const FRotator Next(0.f, FMath::FixedTurn(Yaw, Target, Rate * DeltaTime), 0.f);
    MoveUpdatedComponent(FVector::ZeroVector, Next, false);
}

void UReedLocomotion::SmoothClientPosition(float DeltaSeconds)
{
    AReedPlayer* Player = Cast<AReedPlayer>(CharacterOwner);
    if (!Player || !HasValidData() || NetworkSmoothingMode != ENetworkSmoothingMode::Exponential)
    {
        Super::SmoothClientPosition(DeltaSeconds);
        return;
    }
    // Unreal eases only the Mesh. The gait, armour and Mesh share one root here, so ease that instead.
    SmoothClientPosition_Interpolate(DeltaSeconds);
    const FNetworkPredictionData_Client_Character* Data = GetPredictionData_Client_Character();
    Player->SetDrawnOffset(Data->MeshTranslationOffset, Data->MeshRotationOffset);
}

bool UReedLocomotion::ClientUpdatePositionAfterServerUpdate()
{
    // Replayed moves overwrite the live input.
    const bool bSprint = bWantsToSprint;
    const bool bAim = bFaceAim;
    const bool bUpdated = Super::ClientUpdatePositionAfterServerUpdate();
    bWantsToSprint = bSprint;
    bFaceAim = bAim;
    return bUpdated;
}

FNetworkPredictionData_Client* UReedLocomotion::GetPredictionData_Client() const
{
    if (!ClientPredictionData)
    {
        const_cast<UReedLocomotion*>(this)->ClientPredictionData = new FReedPrediction(*this);
    }
    return ClientPredictionData;
}

void UReedLocomotion::OnClientCorrectionReceived(FNetworkPredictionData_Client_Character& ClientData, float TimeStamp,
    FVector NewLocation, FVector NewVelocity, FMovementBaseInterfaceData* NewMovementBaseInterfaceData,
    FName NewBaseBoneName, bool bHasBase, bool bBaseRelativePosition, uint8 ServerMovementMode,
    FVector ServerGravityDirection)
{
    ++CorrectionCount;
    Super::OnClientCorrectionReceived(ClientData, TimeStamp, NewLocation, NewVelocity, NewMovementBaseInterfaceData,
        NewBaseBoneName, bHasBase, bBaseRelativePosition, ServerMovementMode, ServerGravityDirection);
}
