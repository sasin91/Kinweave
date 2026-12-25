#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ReedLocomotion.generated.h"

enum class EReedSurface : uint8;

namespace ReedGait
{
    // One full cycle is a left and a right step. Lengths are cm, times are seconds.
    struct FStride
    {
        float Length = 0.f;     // Ground covered by one cycle.
        float HalfStance = 0.f; // The planted foot travels from +HalfStance to -HalfStance.
        float Duty = 0.f;       // Fraction of the cycle that a foot stays planted.
    };

    struct FLegPose
    {
        float Pitch = 0.f;
        float Roll = 0.f;
        float Knee = 0.f;
    };

    KINWEAVE_API FStride StrideFor(float Speed);
    // Hip height that lets a straight-ish leg reach both ends of the stance.
    KINWEAVE_API float HipHeightFor(float HalfStance);
    // Sole offset along travel in units of HalfStance, and swing lift from 0 to 1.
    KINWEAVE_API void SoleAt(float Phase, float Duty, float& OutTravel, float& OutLift);
    // Two-bone solve from the hip to the sole, with the knee bending forward.
    KINWEAVE_API FLegPose SolveLeg(const FVector& HipToSole);
}

// Predicts sprint, coyote time and body facing in CharacterMovement's saved moves,
// so the client and server simulate each move from the same input.
UCLASS()
class KINWEAVE_API UReedLocomotion : public UCharacterMovementComponent
{
    GENERATED_BODY()

public:
    UReedLocomotion();

    bool bWantsToSprint = false;
    bool bFaceAim = false;     // Face the camera instead of the direction of travel.
    float SprintBlend = 0.f;   // 0 walking, 1 sprinting.
    float CoyoteRemaining = 0.f;

    // Server corrections received by this client. Useful for proving prediction.
    int32 GetCorrectionCount() const { return CorrectionCount; }

    virtual void ControlledCharacterMove(const FVector& InputVector, float DeltaSeconds) override;
    virtual void UpdateFromCompressedFlags(uint8 Flags) override;
    virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
    virtual void UpdateCharacterStateAfterMovement(float DeltaSeconds) override;
    virtual void PhysicsRotation(float DeltaTime) override;
    virtual void SmoothClientPosition(float DeltaSeconds) override;
    virtual bool ClientUpdatePositionAfterServerUpdate() override;
    virtual class FNetworkPredictionData_Client* GetPredictionData_Client() const override;

protected:
    using Super::OnClientCorrectionReceived;
    virtual void OnClientCorrectionReceived(class FNetworkPredictionData_Client_Character& ClientData, float TimeStamp,
        FVector NewLocation, FVector NewVelocity, FMovementBaseInterfaceData* NewMovementBaseInterfaceData,
        FName NewBaseBoneName, bool bHasBase, bool bBaseRelativePosition, uint8 ServerMovementMode,
        FVector ServerGravityDirection) override;

private:
    void ApplySurface();

    EReedSurface Surface{};
    int32 CorrectionCount = 0;
};
