#include "ReedCameraRig.h"

#include "Camera/CameraComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SpringArmComponent.h"

namespace ReedCamera
{
struct FReedZoomRange
{
    float Min;
    float Default;
    float Max;
};

constexpr FReedZoomRange FootZoom{180.f, 395.f, 800.f};
constexpr FReedZoomRange MountedZoom{420.f, 640.f, 1100.f};
constexpr float ZoomPerNotch = 1.15f;
constexpr float ZoomSpeed = 10.f;
constexpr float MountBlendSpeed = 5.f;

// Framing at the default distances. The view is pitched down 20 degrees from the arm.
constexpr float Shoulder = 120.f;
constexpr float PivotHeight = 185.f;
constexpr float ViewSlope = 0.36397f; // tan(20 degrees)

constexpr float LagSpeed = 15.f;
constexpr float MaxLag = 50.f;
constexpr float MaxLagPerLength = 0.125f; // Tighter when close, where the same lag crosses more of the screen.
constexpr float LagBlendSpeed = 5.f;

constexpr float CutDistance = 150.f;
constexpr float CutTime = 0.25f; // A dismount can replicate a few frames either side of its teleport.
}

UReedCameraRig::UReedCameraRig()
    : FootDistance(ReedCamera::FootZoom.Default)
    , MountedDistance(ReedCamera::MountedZoom.Default)
    , BlendSpeed(ReedCamera::MountBlendSpeed)
{
}

void UReedCameraRig::AddZoom(float Notches)
{
    using namespace ReedCamera;
    const FReedZoomRange& Range = bWasMounted ? MountedZoom : FootZoom;
    float& Distance = bWasMounted ? MountedDistance : FootDistance;
    Distance = FMath::Clamp(Distance * FMath::Pow(ZoomPerNotch, -Notches), Range.Min, Range.Max);
    BlendSpeed = ZoomSpeed;
}

void UReedCameraRig::Update(USpringArmComponent* Arm, UCameraComponent* View, const FReedCameraState& State, float DeltaSeconds)
{
    using namespace ReedCamera;
    const FVector Location = GetOwner()->GetActorLocation();
    const double Expected = GetOwner()->GetVelocity().Size() * DeltaSeconds;
    CutRemaining = FMath::Max(0.f, CutRemaining - DeltaSeconds);
    if (!bHasLastLocation || FVector::Dist(Location, LastLocation) > CutDistance + Expected)
    {
        CutRemaining = CutTime;
    }
    LastLocation = Location;
    bHasLastLocation = true;
    const bool bCut = CutRemaining > 0.f;

    if (State.bMounted != bWasMounted)
    {
        bWasMounted = State.bMounted;
        BlendSpeed = MountBlendSpeed;
    }

    if (Arm)
    {
        // Scaling the shoulder with distance, and the pivot along the view slope, holds the same
        // point at the same place on screen, so zooming only changes the character's size.
        const float Length = GetTargetDistance(State.bMounted);
        const float DefaultLength = State.bMounted ? MountedZoom.Default : FootZoom.Default;
        const float Side = Shoulder * Length / DefaultLength;
        const float Height = PivotHeight + (Length - DefaultLength) * ViewSlope;
        const float Speed = bCut ? 0.f : BlendSpeed; // Zero jumps straight to the target.
        Arm->TargetArmLength = FMath::FInterpTo(Arm->TargetArmLength, Length, DeltaSeconds, Speed);
        Arm->SocketOffset.Y = FMath::FInterpTo(Arm->SocketOffset.Y, Side, DeltaSeconds, Speed);
        Arm->TargetOffset.Z = FMath::FInterpTo(Arm->TargetOffset.Z, Height, DeltaSeconds, Speed);

        // Fade the allowance instead of toggling lag, so mounting at a run does not pop.
        const float AllowedLag = State.bMounted ? 0.f : FMath::Min(MaxLag, Arm->TargetArmLength * MaxLagPerLength);
        LagDistance = bCut ? 0.f : FMath::FInterpTo(LagDistance, AllowedLag, DeltaSeconds, LagBlendSpeed);
        Arm->bEnableCameraLag = LagDistance > 1.f; // The arm reads a zero maximum as unlimited.
        Arm->bUseCameraLagSubstepping = true;
        Arm->CameraLagSpeed = LagSpeed;
        Arm->CameraLagMaxDistance = LagDistance;
    }
    if (View)
    {
        const float TargetFov = State.bMounted ? (State.bFastFlight ? 104.f : 94.f) : (State.bRunning ? 96.f : 90.f);
        View->SetFieldOfView(FMath::FInterpTo(View->FieldOfView, TargetFov, DeltaSeconds, bCut ? 0.f : 5.f));
    }
}
